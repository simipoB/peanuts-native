package dev.nxnative.android;

import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;

/** TombstoneText against a tombstone built here (dm/tools/tests/test_android_tombstone.py): prints the text, or "null" */
public final class TombstoneTextJvmTest {
    private TombstoneTextJvmTest() {}

    private static final class W {
        final ByteArrayOutputStream o = new ByteArrayOutputStream();
        W varint(long v) { while ((v & ~0x7fL) != 0) { o.write((int) ((v & 0x7f) | 0x80)); v >>>= 7; } o.write((int) v); return this; }
        W v(int f, long v) { return varint((long) f << 3).varint(v); }
        W b(int f, byte[] b) { varint((long) f << 3 | 2).varint(b.length); o.write(b, 0, b.length); return this; }
        W s(int f, String s) { return b(f, s.getBytes(StandardCharsets.UTF_8)); }
        W m(int f, W w) { return b(f, w.o.toByteArray()); }
        byte[] bytes() { return o.toByteArray(); }
    }

    private static W frame(long rel, String file, String fn, long off, String id) {
        W f = new W().v(1, rel).v(2, rel + 0x7000000000L).v(3, 0x7ffff000L);
        if (fn != null) f.s(4, fn).v(5, off);
        f.s(6, file);
        if (id != null) f.s(8, id);
        return f;
    }

    private static W thread(long id, String name, W... frames) {
        W t = new W().v(1, id).s(2, name);
        for (W f : frames) t.m(4, f);
        return t;
    }

    public static void main(String[] a) {
        String which = a[0];
        byte[] pb;
        switch (which) {
            case "segv": {
                W t = new W().s(2, "arm64").v(5, 4321).v(6, 1234).v(7, 10123).s(9, "dev.nxnative.android:game")
                    .m(10, new W().v(1, 11).s(2, "SIGSEGV").v(3, 1).s(4, "SEGV_MAPERR").v(8, 1).v(9, 0xdead0000L))
                    .s(14, "boom\nline two")
                    .m(16, new W().v(1, 1234).m(2, thread(1234, "GameThread",
                        frame(0x1a2b3c, "/data/app/lib/arm64/libgame.so", "nn::gfx::Draw", 0x24, "abcdef01"),
                        frame(0x4000, "/system/lib64/libc.so", null, 0, null))))
                    .m(16, new W().v(1, 4321).m(2, thread(4321, "main")))
                    .v(30, 7);                                                // a field this does not know
                pb = t.bytes();
                break;
            }
            case "nothread": pb = new W().v(6, 99).m(10, new W().v(1, 6).s(2, "SIGABRT")).bytes(); break;
            case "truncated": { byte[] f = new W().v(6, 1).s(14, "abort message").bytes(); pb = java.util.Arrays.copyOf(f, f.length - 3); break; }
            case "empty": pb = new byte[0]; break;
            case "junk": pb = new byte[] { (byte) 0xff, (byte) 0xff, (byte) 0xff }; break;
            default: throw new IllegalArgumentException(which);
        }
        System.out.print(TombstoneText.text(pb));
    }
}
