#!/bin/sh
# The L2CAP patch posts the uncongest callback. A failed post does not run it inline.
set -eu
cd "$(dirname "$0")/.."

if ! command -v perl >/dev/null 2>&1; then
    echo "perl is not on PATH. Enter nix develop and run test/run." >&2
    exit 1
fi

root=tmp/l2cap-patch-test
rm -rf "$root"

assert_patched() {
    tree=$1
    utils=$tree/components/bt/host/bluedroid/stack/l2cap/l2c_utils.c
    link=$tree/components/bt/host/bluedroid/stack/l2cap/l2c_link.c
    if grep -q "is_cong_cback_context = TRUE" "$utils"; then
        echo "inline uncongest flag still set in $utils" >&2
        exit 1
    fi
    if ! grep -q "portula P-0081: post" "$utils"; then
        echo "P-0081 call site missing in $utils" >&2
        exit 1
    fi
    if ! grep -q "portula_post_uncongest" "$utils"; then
        echo "post helper missing in $utils" >&2
        exit 1
    fi
    if grep -q "buff_quota / 2" "$utils"; then
        echo "uncongest callback still dropped while the hold queue is full in $utils" >&2
        exit 1
    fi
    if awk '
        /portula P-0081: post the callback/ { show = 1; n = 0 }
        show { n++; if (n <= 8 && /cong_sent = TRUE/) { found = 1 } }
        END { exit found ? 0 : 1 }
    ' "$utils"; then
        echo "failed post still marks the channel congested in $utils" >&2
        exit 1
    fi
    # The failed-post branch is the next few lines and does not call the callback.
    if awk '
        /portula P-0081: post/ { show = 1; n = 0 }
        show { n++; if (n <= 8 && /CongestionStatus_Cb/) { found = 1 } }
        END { exit found ? 0 : 1 }
    ' "$utils"; then
        echo "failed post still calls the congestion callback in $utils" >&2
        exit 1
    fi
    if ! grep -q 'L2CAP_TRACE_ERROR("l2cab is_cong_cback_context")' "$link"; then
        echo "error line missing in $link" >&2
        exit 1
    fi
    if grep -q "portula P-0079" "$link"; then
        echo "hidden error line still present in $link" >&2
        exit 1
    fi
    if ! grep -q "portula_l2c_uncongest_kick();" "$link"; then
        echo "retry kick missing in $link" >&2
        exit 1
    fi
}

check_idempotent() {
    tree=$1
    utils=$tree/components/bt/host/bluedroid/stack/l2cap/l2c_utils.c
    link=$tree/components/bt/host/bluedroid/stack/l2cap/l2c_link.c
    cp "$utils" "$utils.once"
    cp "$link" "$link.once"
    perl tools/patch_l2cap_uncong.pl "$tree"
    cmp "$utils.once" "$utils"
    cmp "$link.once" "$link"
}

fresh=$root/fresh
mkdir -p "$fresh/components/bt/host/bluedroid/stack/l2cap"
cat > "$fresh/components/bt/host/bluedroid/stack/l2cap/l2c_utils.c" <<'EOF'
#include "stack/btu.h"
                    /* Prevent recursive calling */
                    l2cb.is_cong_cback_context = TRUE;
                    (*p_ccb->p_rcb->api.pL2CA_CongestionStatus_Cb)(p_ccb->local_cid, FALSE);
                    l2cb.is_cong_cback_context = FALSE;
void l2cu_check_channel_congestion (tL2C_CCB *p_ccb)
EOF
cat > "$fresh/components/bt/host/bluedroid/stack/l2cap/l2c_link.c" <<'EOF'
    if (l2cb.is_cong_cback_context) {
        /* portula P-0079: already queued. An error line here blocks the Bluetooth task. */
        return;
    }
void l2c_link_check_send_pkts (tL2C_LCB *p_lcb, tL2C_CCB *p_ccb, BT_HDR *p_buf)
EOF
perl tools/patch_l2cap_uncong.pl "$fresh"
assert_patched "$fresh"
check_idempotent "$fresh"

old=$root/old
mkdir -p "$old/components/bt/host/bluedroid/stack/l2cap"
cat > "$old/components/bt/host/bluedroid/stack/l2cap/l2c_utils.c" <<'EOF'
#include "stack/btu.h"
#include "osi/thread.h"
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

void l2cu_check_channel_congestion (tL2C_CCB *p_ccb)
{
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
}
EOF
cat > "$old/components/bt/host/bluedroid/stack/l2cap/l2c_link.c" <<'EOF'
    if (l2cb.is_cong_cback_context) {
        L2CAP_TRACE_ERROR("l2cab is_cong_cback_context");
        return;
    }
void l2c_link_check_send_pkts (tL2C_LCB *p_lcb, tL2C_CCB *p_ccb, BT_HDR *p_buf)
EOF
perl tools/patch_l2cap_uncong.pl "$old"
assert_patched "$old"
check_idempotent "$old"

held=$root/held
mkdir -p "$held/components/bt/host/bluedroid/stack/l2cap"
cat > "$held/components/bt/host/bluedroid/stack/l2cap/l2c_utils.c" <<'EOF'
#include "stack/btu.h"
#include "osi/thread.h"
static BOOLEAN portula_post_uncongest(tL2C_CCB *p_ccb);
static void portula_l2c_uncongest_deferred(void *context)
{
    tL2C_CCB *p_ccb = (tL2C_CCB *)context;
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
}
void l2cu_check_channel_congestion (tL2C_CCB *p_ccb)
{
                    /* portula P-0081: post the callback. A failed post does not run it inline. */
                    if (!portula_post_uncongest(p_ccb)) {
                        p_ccb->cong_sent = TRUE;
                        portula_remember_retry(p_ccb);
                        portula_arm_uncongest_retry();
                    }
}
        if (!p_ccb->in_use || p_ccb->local_cid != portula_uncongest_cid[i] ||
                p_ccb->p_lcb == NULL || !p_ccb->p_lcb->in_use ||
                l2cu_find_ccb_by_cid(p_ccb->p_lcb, p_ccb->local_cid) != p_ccb ||
                !p_ccb->cong_sent) {
EOF
cat > "$held/components/bt/host/bluedroid/stack/l2cap/l2c_link.c" <<'EOF'
    if (l2cb.is_cong_cback_context) {
        L2CAP_TRACE_ERROR("l2cab is_cong_cback_context");
        return;
    }
void l2c_link_check_send_pkts (tL2C_LCB *p_lcb, tL2C_CCB *p_ccb, BT_HDR *p_buf)
EOF
perl tools/patch_l2cap_uncong.pl "$held"
assert_patched "$held"
check_idempotent "$held"
utils=$held/components/bt/host/bluedroid/stack/l2cap/l2c_utils.c
count=$(grep -c "portula P-0081: post the callback" "$utils")
if [ "$count" -ne 1 ]; then
    echo "uncongest comment count is $count" >&2
    exit 1
fi

echo "l2cap patch: fresh and upgraded"
