#!/usr/bin/perl
# A full A2DP source queue still signals data_ready (P-0078).
use strict;
use warnings;

my $idf = $ARGV[0] // "";
if ($idf eq "") {
    die "IDF_PATH is unset\n";
}
my $path = "$idf/components/bt/host/bluedroid/btc/profile/std/a2dp/btc_a2dp_source_ext_codec.c";
open my $in, "<", $path or die "cannot read $path: $!\n";
local $/;
my $text = <$in>;
close $in;

if ($text =~ /portula P-0078/) {
    exit 0;
}

my $old = <<'EOF';
    if (fixed_queue_length(a2dp_source_local_param.audio_tx_q) > MAX_OUTPUT_A2DP_SRC_FRAME_QUEUE_SZ) {
        APPL_TRACE_WARNING("%s audio tx queue overflow: %d", __func__, fixed_queue_length(a2dp_source_local_param.audio_tx_q));
        return FALSE;
    }

    fixed_queue_enqueue(a2dp_source_local_param.audio_tx_q, p_buf, FIXED_QUEUE_MAX_TIMEOUT);
EOF
my $new = <<'EOF';
    if (fixed_queue_length(a2dp_source_local_param.audio_tx_q) > MAX_OUTPUT_A2DP_SRC_FRAME_QUEUE_SZ) {
        /* portula P-0078: a rejected frame never calls data_ready, so the queue stays full. */
        static int portula_tx_drops;
        BT_HDR *old = (BT_HDR *)fixed_queue_dequeue(a2dp_source_local_param.audio_tx_q, 0);
        if (old != NULL) {
            osi_free(old);
        }
        portula_tx_drops++;
        if (portula_tx_drops == 1 || (portula_tx_drops % 256) == 0) {
            APPL_TRACE_WARNING("%s audio tx queue drop %d", __func__, portula_tx_drops);
        }
    }

    fixed_queue_enqueue(a2dp_source_local_param.audio_tx_q, p_buf, FIXED_QUEUE_MAX_TIMEOUT);
EOF
my $n = ($text =~ s/\Q$old\E/$new/);
if ($n != 1) {
    die "A2DP tx queue site not found in $path\n";
}
open my $out, ">", $path or die "cannot write $path: $!\n";
print $out $text;
close $out;
