package dev.nxnative.android;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * A native crash's tombstone as text, for Share log (ExitWatch writes it beside the run's log as <log name without .log>.tombstone.txt). Android 12+ keeps the
 * tombstone with the exit record (ApplicationExitInfo.getTraceInputStream for REASON_CRASH_NATIVE), as a protobuf of debuggerd's tombstone.proto; the log's
 * own [RED] crash: block names only the host's view of the fault, and a crash outside the host's signal handler (a driver thread, the launcher's JNI) leaves
 * the log without one. This reads what symbolicating it needs (llvm-addr2line -f -C -e <unstripped .so> <rel_pc>): the signal and fault address, the abort
 * message, the crashing thread and its backtrace (each frame's relative pc, its file, function and build ID). Plain Java, no Android: TombstoneTextJvmTest.
 * Fields (tombstone.proto): Tombstone pid 5, tid 6, command_line 9 (repeated), signal_info 10, abort_message 14, threads 16 (map<uint32, Thread>: key 1,
 * value 2); Signal number 1, name 2, code 3, code_name 4, has_fault_address 8, fault_address 9; Thread id 1, name 2, current_backtrace 4; BacktraceFrame
 * rel_pc 1, pc 2, function_name 4, function_offset 5, file_name 6, build_id 8.
 */
public final class TombstoneText {
    private TombstoneText() {}

    /** The most frames written for the crashing thread (a deep recursion's backtrace is cut) */
    static final int MAX_FRAMES = 64;

    /** The text, or null when the bytes are not a tombstone this can read */
    public static String text(byte[] pb) {
        if (pb == null || pb.length == 0) return null;
        try {
            P p = new P(pb, 0, pb.length);
            long pid = -1, tid = -1;
            List<String> cmd = new ArrayList<>();
            String abort = null;
            Sig sig = null;
            Map<Long, Th> threads = new LinkedHashMap<>();
            while (p.more()) {
                long key = p.varint();
                int f = (int) (key >>> 3), t = (int) (key & 7);
                if (f == 5 && t == 0) pid = p.varint();
                else if (f == 6 && t == 0) tid = p.varint();
                else if (f == 9 && t == 2) cmd.add(p.string());
                else if (f == 10 && t == 2) sig = sig(p.sub());
                else if (f == 14 && t == 2) abort = p.string();
                else if (f == 16 && t == 2) {
                    P e = p.sub();
                    long id = -1;
                    Th th = null;
                    while (e.more()) {
                        long k = e.varint();
                        int ef = (int) (k >>> 3), et = (int) (k & 7);
                        if (ef == 1 && et == 0) id = e.varint();
                        else if (ef == 2 && et == 2) th = thread(e.sub());
                        else e.skip(et);
                    }
                    if (th != null) threads.put(id >= 0 ? id : th.id, th);
                } else p.skip(t);
            }
            if (tid < 0 && sig == null && threads.isEmpty()) return null;
            StringBuilder s = new StringBuilder();
            s.append("Native crash (Android's tombstone)\n");
            if (!cmd.isEmpty()) s.append("process: ").append(String.join(" ", cmd)).append('\n');
            s.append("pid ").append(pid).append(", tid ").append(tid).append('\n');
            if (sig != null) {
                s.append("signal ").append(sig.number);
                if (sig.name != null) s.append(" (").append(sig.name).append(')');
                s.append(", code ").append(sig.code);
                if (sig.codeName != null) s.append(" (").append(sig.codeName).append(')');
                if (sig.hasFault) s.append(", fault address 0x").append(Long.toHexString(sig.fault));
                s.append('\n');
            }
            if (abort != null && !abort.isEmpty()) s.append("abort message: ").append(abort.replace('\n', ' ')).append('\n');
            Th crashed = threads.get(tid);
            if (crashed == null) s.append("the crashing thread is not in the tombstone\n");
            else {
                s.append("thread ").append(tid).append(crashed.name == null ? "" : " \"" + crashed.name + "\"").append(", backtrace:\n");
                int n = Math.min(MAX_FRAMES, crashed.frames.size());
                for (int i = 0; i < n; i++) {
                    Fr fr = crashed.frames.get(i);
                    s.append(String.format("  #%02d pc %016x  %s", i, fr.relPc, fr.file == null || fr.file.isEmpty() ? "<unknown>" : fr.file));
                    if (fr.function != null && !fr.function.isEmpty()) s.append(" (").append(fr.function).append('+').append(fr.offset).append(')');
                    if (fr.buildId != null && !fr.buildId.isEmpty()) s.append(" (BuildId: ").append(fr.buildId).append(')');
                    s.append('\n');
                }
                if (crashed.frames.size() > n) s.append("  ... ").append(crashed.frames.size() - n).append(" more frames\n");
            }
            if (threads.size() > 1) {
                s.append("other threads:");
                int k = 0;
                for (Map.Entry<Long, Th> e : threads.entrySet()) {
                    if (e.getKey() == tid) continue;
                    if (k++ == 48) { s.append(" ..."); break; }
                    s.append(' ').append(e.getKey()).append(e.getValue().name == null ? "" : "=" + e.getValue().name);
                }
                s.append('\n');
            }
            return s.toString();
        } catch (RuntimeException e) {
            return null;
        }
    }

    private static final class Sig { long number, code, fault; String name, codeName; boolean hasFault; }
    private static final class Th { long id = -1; String name; final List<Fr> frames = new ArrayList<>(); }
    private static final class Fr { long relPc, offset; String file, function, buildId; }

    private static Sig sig(P p) {
        Sig s = new Sig();
        while (p.more()) {
            long k = p.varint();
            int f = (int) (k >>> 3), t = (int) (k & 7);
            if (f == 1 && t == 0) s.number = (int) p.varint();
            else if (f == 2 && t == 2) s.name = p.string();
            else if (f == 3 && t == 0) s.code = (int) p.varint();
            else if (f == 4 && t == 2) s.codeName = p.string();
            else if (f == 8 && t == 0) s.hasFault = p.varint() != 0;
            else if (f == 9 && t == 0) s.fault = p.varint();
            else p.skip(t);
        }
        return s;
    }

    private static Th thread(P p) {
        Th th = new Th();
        while (p.more()) {
            long k = p.varint();
            int f = (int) (k >>> 3), t = (int) (k & 7);
            if (f == 1 && t == 0) th.id = p.varint();
            else if (f == 2 && t == 2) th.name = p.string();
            else if (f == 4 && t == 2) th.frames.add(frame(p.sub()));
            else p.skip(t);
        }
        return th;
    }

    private static Fr frame(P p) {
        Fr fr = new Fr();
        while (p.more()) {
            long k = p.varint();
            int f = (int) (k >>> 3), t = (int) (k & 7);
            if (f == 1 && t == 0) fr.relPc = p.varint();
            else if (f == 4 && t == 2) fr.function = p.string();
            else if (f == 5 && t == 0) fr.offset = p.varint();
            else if (f == 6 && t == 2) fr.file = p.string();
            else if (f == 8 && t == 2) fr.buildId = p.string();
            else p.skip(t);
        }
        return fr;
    }

    /** The protobuf wire format, as far as text reads it */
    private static final class P {
        private final byte[] b;
        private final int end;
        private int i;

        P(byte[] b, int from, int to) { this.b = b; this.i = from; this.end = to; }

        boolean more() { return i < end; }

        long varint() {
            long v = 0;
            for (int shift = 0; shift < 64; shift += 7) {
                if (i >= end) throw new IllegalArgumentException("past the end");
                int x = b[i++] & 0xff;
                v |= (long) (x & 0x7f) << shift;
                if (x < 0x80) return v;
            }
            throw new IllegalArgumentException("a varint longer than 10 bytes");
        }

        private int len() {
            long n = varint();
            if (n < 0 || n > end - i) throw new IllegalArgumentException("a length past the end");
            return (int) n;
        }

        P sub() { int n = len(); P p = new P(b, i, i + n); i += n; return p; }

        String string() { int n = len(); String s = new String(b, i, n, StandardCharsets.UTF_8); i += n; return s; }

        void skip(int type) {
            switch (type) {
                case 0: varint(); break;
                case 1: if (end - i < 8) throw new IllegalArgumentException("past the end"); i += 8; break;
                case 2: { int n = len(); i += n; break; }
                case 5: if (end - i < 4) throw new IllegalArgumentException("past the end"); i += 4; break;
                default: throw new IllegalArgumentException("wire type " + type);
            }
        }
    }
}
