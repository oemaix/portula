#!/usr/bin/perl
# Post the L2CAP uncongest callback (P-0080).
# A failed post retries and does not run the callback inline (P-0081).
# The early return keeps its error line. P-0079 had removed it.
use strict;
use warnings;

my $idf = $ARGV[0] // "";
if ($idf eq "") {
    die "IDF_PATH is unset\n";
}

sub slurp {
    my ($path) = @_;
    open my $in, "<", $path or die "cannot read $path: $!\n";
    local $/;
    my $text = <$in>;
    close $in;
    return $text;
}

sub store {
    my ($path, $text) = @_;
    open my $out, ">", $path or die "cannot write $path: $!\n";
    print $out $text;
    close $out;
}

# Returns 1 on one replacement, 0 if absent, dies if the needle repeats.
sub swap_one {
    my ($text, $old, $new) = @_;
    my $start = index($$text, $old);
    return 0 if $start < 0;
    if (index($$text, $old, $start + length($old)) >= 0) {
        die "patch needle matched more than once\n";
    }
    substr($$text, $start, length($old), $new);
    return 1;
}

my $fn = <<'EOF';
/* portula P-0081: the uncongest callback runs after this call returns.
** Running it inside l2cu_check_channel_congestion leaves the frame queued.
** A failed post retries. It does not run the callback inline.
*/
#define PORTULA_UNCONG_SLOTS 4

static tL2C_CCB *portula_uncongest_retry[PORTULA_UNCONG_SLOTS];
static UINT16 portula_uncongest_cid[PORTULA_UNCONG_SLOTS];
static tL2C_CCB *portula_uncongest_inflight[PORTULA_UNCONG_SLOTS];
static osi_alarm_t *portula_uncongest_alarm;

static void portula_l2c_uncongest_deferred(void *context);
static BOOLEAN portula_post_uncongest(tL2C_CCB *p_ccb);
static void portula_arm_uncongest_retry(void);
static void portula_l2c_uncongest_kick_cb(void *context);
static void portula_uncongest_alarm_cb(void *data);
void portula_l2c_uncongest_kick(void);

static int portula_slot_has(tL2C_CCB **slots, tL2C_CCB *p_ccb)
{
    int i;

    for (i = 0; i < PORTULA_UNCONG_SLOTS; i++) {
        if (slots[i] == p_ccb) {
            return 1;
        }
    }
    return 0;
}

static void portula_slot_add(tL2C_CCB **slots, tL2C_CCB *p_ccb)
{
    int i;

    if (p_ccb == NULL || portula_slot_has(slots, p_ccb)) {
        return;
    }
    for (i = 0; i < PORTULA_UNCONG_SLOTS; i++) {
        if (slots[i] == NULL) {
            slots[i] = p_ccb;
            return;
        }
    }
}

static void portula_slot_del(tL2C_CCB **slots, tL2C_CCB *p_ccb)
{
    int i;

    for (i = 0; i < PORTULA_UNCONG_SLOTS; i++) {
        if (slots[i] == p_ccb) {
            slots[i] = NULL;
        }
    }
}

static void portula_remember_retry(tL2C_CCB *p_ccb)
{
    int i;

    for (i = 0; i < PORTULA_UNCONG_SLOTS; i++) {
        if (portula_uncongest_retry[i] == p_ccb) {
            portula_uncongest_cid[i] = p_ccb->local_cid;
            return;
        }
    }
    for (i = 0; i < PORTULA_UNCONG_SLOTS; i++) {
        if (portula_uncongest_retry[i] == NULL) {
            portula_uncongest_retry[i] = p_ccb;
            portula_uncongest_cid[i] = p_ccb->local_cid;
            return;
        }
    }
}

static void portula_l2c_uncongest_deferred(void *context)
{
    tL2C_CCB *p_ccb = (tL2C_CCB *)context;

    portula_slot_del(portula_uncongest_inflight, p_ccb);
    portula_slot_del(portula_uncongest_retry, p_ccb);
    if (p_ccb == NULL || !p_ccb->in_use || p_ccb->p_lcb == NULL || !p_ccb->p_lcb->in_use) {
        return;
    }
    if (l2cu_find_ccb_by_cid(p_ccb->p_lcb, p_ccb->local_cid) != p_ccb) {
        return;
    }
    /* A full hold queue still has to tell AVDT. Dropping this callback stalls the stream. */
    if (p_ccb->cong_sent) {
        p_ccb->cong_sent = FALSE;
    }
    if (p_ccb->p_rcb != NULL && p_ccb->p_rcb->api.pL2CA_CongestionStatus_Cb != NULL) {
        (*p_ccb->p_rcb->api.pL2CA_CongestionStatus_Cb)(p_ccb->local_cid, FALSE);
    }
    l2c_link_check_send_pkts(p_ccb->p_lcb, NULL, NULL);
}

static BOOLEAN portula_post_uncongest(tL2C_CCB *p_ccb)
{
    osi_thread_t *thread;

    if (p_ccb == NULL) {
        return FALSE;
    }
    if (portula_slot_has(portula_uncongest_inflight, p_ccb)) {
        return TRUE;
    }
    thread = btu_get_current_thread();
    if (thread == NULL) {
        return FALSE;
    }
    if (!osi_thread_post(thread, portula_l2c_uncongest_deferred, p_ccb, 0, 0)) {
        return FALSE;
    }
    portula_slot_add(portula_uncongest_inflight, p_ccb);
    return TRUE;
}

static void portula_arm_uncongest_retry(void)
{
    if (portula_uncongest_alarm == NULL) {
        portula_uncongest_alarm = osi_alarm_new("p_uncong", portula_uncongest_alarm_cb, NULL, 0);
    }
    if (portula_uncongest_alarm == NULL || osi_alarm_is_active(portula_uncongest_alarm)) {
        return;
    }
    osi_alarm_set(portula_uncongest_alarm, 20);
}

void portula_l2c_uncongest_kick(void)
{
    int i;
    BOOLEAN pending = FALSE;
    BOOLEAN any = FALSE;

    for (i = 0; i < PORTULA_UNCONG_SLOTS; i++) {
        if (portula_uncongest_retry[i] != NULL) {
            any = TRUE;
            break;
        }
    }
    if (!any) {
        return;
    }
    for (i = 0; i < PORTULA_UNCONG_SLOTS; i++) {
        tL2C_CCB *p_ccb = portula_uncongest_retry[i];

        if (p_ccb == NULL) {
            continue;
        }
        if (!p_ccb->in_use || p_ccb->local_cid != portula_uncongest_cid[i] ||
                p_ccb->p_lcb == NULL || !p_ccb->p_lcb->in_use ||
                l2cu_find_ccb_by_cid(p_ccb->p_lcb, p_ccb->local_cid) != p_ccb) {
            portula_uncongest_retry[i] = NULL;
            continue;
        }
        if (portula_post_uncongest(p_ccb)) {
            portula_uncongest_retry[i] = NULL;
            continue;
        }
        pending = TRUE;
    }
    if (pending) {
        portula_arm_uncongest_retry();
    } else if (portula_uncongest_alarm != NULL &&
            osi_alarm_is_active(portula_uncongest_alarm)) {
        osi_alarm_cancel(portula_uncongest_alarm);
    }
}

static void portula_l2c_uncongest_kick_cb(void *context)
{
    (void)context;
    portula_l2c_uncongest_kick();
}

static void portula_uncongest_alarm_cb(void *data)
{
    osi_thread_t *thread = btu_get_current_thread();

    (void)data;
    if (thread == NULL) {
        return;
    }
    if (!osi_thread_post(thread, portula_l2c_uncongest_kick_cb, NULL, 0, 0) &&
            portula_uncongest_alarm != NULL) {
        osi_alarm_set(portula_uncongest_alarm, 20);
    }
}

EOF

my $old_fn = <<'EOF';
/* portula P-0080: the uncongest callback sends one media frame. Running it
** inside l2cu_check_channel_congestion leaves that frame on the hold queue.
*/
static void portula_l2c_uncongest_deferred(void *context)
{
    tL2C_CCB *p_ccb = (tL2C_CCB *)context;

    if (p_ccb == NULL || !p_ccb->in_use || p_ccb->p_lcb == NULL || !p_ccb->p_lcb->in_use) {
        return;
    }
    if (l2cu_find_ccb_by_cid(p_ccb->p_lcb, p_ccb->local_cid) != p_ccb) {
        return;
    }
    if (p_ccb->cong_sent) {
        return;
    }
    if (p_ccb->p_rcb != NULL && p_ccb->p_rcb->api.pL2CA_CongestionStatus_Cb != NULL) {
        (*p_ccb->p_rcb->api.pL2CA_CongestionStatus_Cb)(p_ccb->local_cid, FALSE);
    }
    l2c_link_check_send_pkts(p_ccb->p_lcb, NULL, NULL);
}

EOF

my $new_site = <<'EOF';
                    /* portula P-0081: post the callback. A failed post does not run it inline. */
                    if (!portula_post_uncongest(p_ccb)) {
                        portula_remember_retry(p_ccb);
                        portula_arm_uncongest_retry();
                    }
EOF

my $old_p0080 = <<'EOF';
                    /* portula P-0080: post the callback. An inline call leaves the frame unsent. */
                    if (btu_get_current_thread() == NULL ||
                            !osi_thread_post(btu_get_current_thread(), portula_l2c_uncongest_deferred,
                                             p_ccb, 0, 0)) {
                        l2cb.is_cong_cback_context = TRUE;
                        (*p_ccb->p_rcb->api.pL2CA_CongestionStatus_Cb)(p_ccb->local_cid, FALSE);
                        l2cb.is_cong_cback_context = FALSE;
                        /* portula P-0075: that callback can queue one buffer and return. */
                        if (p_ccb->p_lcb != NULL) {
                            l2c_link_check_send_pkts(p_ccb->p_lcb, NULL, NULL);
                        }
                    }
EOF

my $old_p0075 = <<'EOF';
                    /* Prevent recursive calling */
                    l2cb.is_cong_cback_context = TRUE;
                    (*p_ccb->p_rcb->api.pL2CA_CongestionStatus_Cb)(p_ccb->local_cid, FALSE);
                    l2cb.is_cong_cback_context = FALSE;
                    /* portula P-0075: that callback can queue one buffer and return. */
                    if (p_ccb->p_lcb != NULL) {
                        l2c_link_check_send_pkts(p_ccb->p_lcb, NULL, NULL);
                    }
EOF

my $old_stock = <<'EOF';
                    /* Prevent recursive calling */
                    l2cb.is_cong_cback_context = TRUE;
                    (*p_ccb->p_rcb->api.pL2CA_CongestionStatus_Cb)(p_ccb->local_cid, FALSE);
                    l2cb.is_cong_cback_context = FALSE;
EOF

my $utils = "$idf/components/bt/host/bluedroid/stack/l2cap/l2c_utils.c";
my $utils_text = slurp($utils);
my $utils_orig = $utils_text;

if ($utils_text !~ /#include "osi\/thread.h"/) {
    if (!swap_one(\$utils_text, "#include \"stack/btu.h\"\n",
            "#include \"stack/btu.h\"\n#include \"osi/thread.h\"\n")) {
        die "btu.h include not found in $utils\n";
    }
}
if ($utils_text !~ /#include "osi\/alarm.h"/) {
    if (!swap_one(\$utils_text, "#include \"osi/thread.h\"\n",
            "#include \"osi/thread.h\"\n#include \"osi/alarm.h\"\n")) {
        die "thread.h include not found in $utils\n";
    }
}

if ($utils_text !~ /portula_post_uncongest/) {
    my $anchor = "void l2cu_check_channel_congestion (tL2C_CCB *p_ccb)\n";
    if (!swap_one(\$utils_text, $old_fn, $fn)) {
        if (!swap_one(\$utils_text, $anchor, $fn . $anchor)) {
            die "l2cu_check_channel_congestion not found in $utils\n";
        }
    }
}

if ($utils_text !~ /portula P-0081: post the callback/) {
    my $replaced = 0;
    for my $old ($old_p0080, $old_p0075, $old_stock) {
        if (swap_one(\$utils_text, $old, $new_site)) {
            $replaced = 1;
            last;
        }
    }
    if (!$replaced) {
        die "L2CAP uncongest call site not found in $utils\n";
    }
}

# An image that already has P-0081 still drops the callback while the hold queue
# is above half, and a failed post marks the channel congested. Both stall AVDT.
my $swallow = <<'EOF';
    size_t q_count;

    portula_slot_del(portula_uncongest_inflight, p_ccb);
    portula_slot_del(portula_uncongest_retry, p_ccb);
    if (p_ccb == NULL || !p_ccb->in_use || p_ccb->p_lcb == NULL || !p_ccb->p_lcb->in_use) {
        return;
    }
    if (l2cu_find_ccb_by_cid(p_ccb->p_lcb, p_ccb->local_cid) != p_ccb) {
        return;
    }
    q_count = fixed_queue_length(p_ccb->xmit_hold_q);
    if (p_ccb->cong_sent) {
        if (p_ccb->buff_quota != 0 && q_count > (p_ccb->buff_quota / 2)) {
            return;
        }
        p_ccb->cong_sent = FALSE;
    }
EOF
my $deliver = <<'EOF';
    portula_slot_del(portula_uncongest_inflight, p_ccb);
    portula_slot_del(portula_uncongest_retry, p_ccb);
    if (p_ccb == NULL || !p_ccb->in_use || p_ccb->p_lcb == NULL || !p_ccb->p_lcb->in_use) {
        return;
    }
    if (l2cu_find_ccb_by_cid(p_ccb->p_lcb, p_ccb->local_cid) != p_ccb) {
        return;
    }
    /* A full hold queue still has to tell AVDT. Dropping this callback stalls the stream. */
    if (p_ccb->cong_sent) {
        p_ccb->cong_sent = FALSE;
    }
EOF
swap_one(\$utils_text, $swallow, $deliver);

my $fail_cong = <<'EOF';
                    if (!portula_post_uncongest(p_ccb)) {
                        p_ccb->cong_sent = TRUE;
                        portula_remember_retry(p_ccb);
                        portula_arm_uncongest_retry();
                    }
EOF
my $fail_clear = <<'EOF';
                    if (!portula_post_uncongest(p_ccb)) {
                        portula_remember_retry(p_ccb);
                        portula_arm_uncongest_retry();
                    }
EOF
swap_one(\$utils_text, $fail_cong, $fail_clear);

my $kick_cong = <<'EOF';
                l2cu_find_ccb_by_cid(p_ccb->p_lcb, p_ccb->local_cid) != p_ccb ||
                !p_ccb->cong_sent) {
EOF
my $kick_keep = <<'EOF';
                l2cu_find_ccb_by_cid(p_ccb->p_lcb, p_ccb->local_cid) != p_ccb) {
EOF
swap_one(\$utils_text, $kick_cong, $kick_keep);

if ($utils_text ne $utils_orig) {
    store($utils, $utils_text);
}

my $link = "$idf/components/bt/host/bluedroid/stack/l2cap/l2c_link.c";
my $link_text = slurp($link);
my $link_orig = $link_text;
my $hidden = <<'EOF';
    if (l2cb.is_cong_cback_context) {
        /* portula P-0079: already queued. An error line here blocks the Bluetooth task. */
        return;
    }
EOF
my $shown = <<'EOF';
    if (l2cb.is_cong_cback_context) {
        L2CAP_TRACE_ERROR("l2cab is_cong_cback_context");
        return;
    }
EOF
my $shown_kick = <<'EOF';
    if (l2cb.is_cong_cback_context) {
        L2CAP_TRACE_ERROR("l2cab is_cong_cback_context");
        return;
    }
    portula_l2c_uncongest_kick();
EOF
if (!swap_one(\$link_text, $hidden, $shown) && $link_text =~ /portula P-0079/) {
    die "P-0079 site not found in $link\n";
}
if ($link_text !~ /portula_l2c_uncongest_kick\(\)/) {
    my $sig = "void l2c_link_check_send_pkts (tL2C_LCB *p_lcb, tL2C_CCB *p_ccb, BT_HDR *p_buf)\n";
    if (!swap_one(\$link_text, $sig, "void portula_l2c_uncongest_kick(void);\n\n" . $sig)) {
        die "l2c_link_check_send_pkts not found in $link\n";
    }
    if (!swap_one(\$link_text, $shown, $shown_kick)) {
        die "uncongest return not found in $link\n";
    }
}
if ($link_text ne $link_orig) {
    store($link, $link_text);
}
