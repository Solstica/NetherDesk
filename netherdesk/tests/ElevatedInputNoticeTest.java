// SPDX-License-Identifier: GPL-3.0-only
package cn.crossdesk.mobile;

final class ElevatedInputNoticeTest {
    static void expect(boolean value) {
        if (!value) throw new AssertionError("notice state regression");
    }
    static void blocked(RemoteElevatedInputNotice s, long t) {
        s.observe(true, Boolean.FALSE, "user-desktop", Boolean.TRUE, t);
    }
    public static void main(String[] args) {
        RemoteElevatedInputNotice s = new RemoteElevatedInputNotice();
        expect(!s.take(true, 0));
        blocked(s, 10);
        expect(!s.take(false, 11)); // background/view-only/no focus never consumes it
        expect(s.take(true, 12));
        expect(!s.take(true, 13));
        blocked(s, 100);
        expect(!s.take(true, 101));
        s.observe(true, false, "user-desktop", null, 102); // valid old peer/exit
        expect(!s.take(true, 103));
        blocked(s, 104);
        expect(s.take(true, 105));
        s.observe(true, true, "user-desktop", true, 106); // service active: not the same condition
        expect(!s.take(true, 107));
        s.observe(true, false, "secure-desktop", true, 108);
        expect(!s.take(true, 109));
        s.observe(false, false, "user-desktop", true, 110);
        expect(!s.take(true, 111));
        s.observe(true, "false", "user-desktop", true, 112);
        expect(!s.take(true, 113));
        s.observe(true, false, "user-desktop", "true", 114);
        expect(!s.take(true, 115));
        blocked(s, 116);
        expect(!s.take(true, 3117)); // stale status cannot show a warning
        blocked(s, 3120);
        expect(s.take(true, 3121));
        blocked(s, 7000); // a fresh episode after long observation gap
        expect(s.take(true, 7001));
        s.reset();
        expect(!s.take(true, 7002));
        // New NativeSession never inherits the old session's status.
        RemoteElevatedInputNotice next = new RemoteElevatedInputNotice();
        expect(!next.take(true, 7002));
        blocked(next, 7100);
        expect(!next.take(false, 7101));
        expect(next.take(true, 7102));
        System.out.println("PASS elevated input notice lifecycle and scope");
    }
}
