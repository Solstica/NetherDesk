package cn.crossdesk.mobile;

import java.io.*;
import java.util.concurrent.atomic.AtomicInteger;

final class RemoteDropPolicyTest {
    static void check(boolean good) { if (!good) throw new AssertionError(); }
    static void rejected(byte[] data, long expected, int validSteps) throws Exception {
        AtomicInteger count = new AtomicInteger();
        try {
            RemoteDropPolicy.copy(new ByteArrayInputStream(data), new ByteArrayOutputStream(),
                expected, () -> count.incrementAndGet() <= validSteps);
            throw new AssertionError("read not rejected");
        } catch (IOException ok) { }
    }
    public static void main(String[] args) throws Exception {
        for (String name : new String[]{"report.pdf","实验记录.xlsx","photo.jpeg","empty"})
            check(RemoteDropPolicy.name(name));
        for (String name : new String[]{null,"","..","../x","a/b","a\\b","C:secret","NUL.txt","COM¹","a.",
                " bad","bad ","x\u202Etxt","bad\nname","con .doc","a".repeat(241)})
            check(!RemoteDropPolicy.name(name));
        for (String mime : new String[]{"application/pdf","image/jpeg","application/octet-stream","text/plain"})
            check(RemoteDropPolicy.mime(mime));
        for (String mime : new String[]{null,"*/*","application/*","vnd.android.document/directory","inode/directory",
                "application/x-directory","text/uri-list","invalid","image/png\n"})
            check(!RemoteDropPolicy.mime(mime));
        check(RemoteDropPolicy.size(0,0));
        check(RemoteDropPolicy.size(RemoteDropPolicy.MAX_FILE, RemoteDropPolicy.MAX_FILE));
        check(!RemoteDropPolicy.size(-1,0));
        check(!RemoteDropPolicy.size(RemoteDropPolicy.MAX_FILE+1,0));
        check(!RemoteDropPolicy.size(1,RemoteDropPolicy.MAX_BATCH));
        check(!RemoteDropPolicy.size(Long.MAX_VALUE, Long.MAX_VALUE));
        ByteArrayOutputStream dst = new ByteArrayOutputStream();
        RemoteDropPolicy.copy(new ByteArrayInputStream(new byte[]{1,2,3}), dst, 3, () -> true);
        check(java.util.Arrays.equals(dst.toByteArray(),new byte[]{1,2,3}));
        rejected(new byte[]{1},0,99); rejected(new byte[]{1},2,99);
        rejected(new byte[]{1,2},2,0); rejected(new byte[]{1,2},2,1);
        System.out.println("PASS: production drop policy, MIME/name/size denial, bounded exact-copy, cancellation");
    }
}
