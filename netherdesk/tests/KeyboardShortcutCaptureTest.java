package cn.crossdesk.mobile;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.concurrent.atomic.AtomicInteger;

/** Plain JVM tests for exactly the same claim and bounded Windows chord used by Android. */
final class KeyboardShortcutCaptureTest {
    private static void check(boolean ok) { if(!ok) throw new AssertionError(); }
    static void expect(List<String> got, String... x) { if (!got.equals(Arrays.asList(x))) throw new AssertionError(got.toString()); }
    public static void main(String[] args) {
        AltTabClaim claim = new AltTabClaim();
        AtomicInteger sent=new AtomicInteger();
        java.util.function.BooleanSupplier send=()->{sent.incrementAndGet();return true;};
        check(!claim.tab(false,true,1,true,false,0,true,send));
        check(!claim.tab(true,false,1,true,false,0,true,send));
        check(!claim.tab(true,true,1,true,false,0,false,send));
        check(!claim.tab(true,true,1,true,false,2,true,send));
        check(!claim.tab(true,true,1,true,false,0,true,()->false));
        check(sent.get()==0);
        check(claim.tab(true,true,1,true,false,0,true,send));
        check(claim.tab(true,true,1,true,false,1,false,send));
        check(!claim.tab(true,true,2,false,true,0,true,send));
        check(claim.tab(true,true,1,false,true,0,false,send)); // Alt released first
        check(sent.get()==1);
        check(claim.tab(true,true,3,true,false,0,true,send));
        claim.releaseDevice(3);
        check(!claim.tab(true,true,3,true,false,1,true,send));
        check(claim.tab(true,true,2,true,false,0,true,send));
        check(!claim.tab(false,true,2,false,true,0,false,send)); // no consume after focus/session loss
        check(!claim.tab(true,true,2,true,false,2,true,send)); // never re-arm from repeat
        check(sent.get()==3);
        Set<Integer> held=new HashSet<>(); List<String> out=new ArrayList<>();
        RemoteAltTabChord.Sender wire=(code,down)->out.add(code+(down?"+":"-"));
        check(RemoteAltTabChord.send(false, held::contains, wire));expect(out,"18+","9+","9-","18-");
        out.clear();held.add(18);
        check(RemoteAltTabChord.send(false, held::contains, wire));expect(out,"9+","9-");
        out.clear();check(RemoteAltTabChord.send(true, held::contains, wire));expect(out,"16+","9+","9-","16-");
        out.clear();held.add(16);
        check(RemoteAltTabChord.send(true, held::contains, wire));expect(out,"9+","9-");
        out.clear();check(!RemoteAltTabChord.send(false,held::contains,wire));expect(out);
        held.clear();held.add(17);check(!RemoteAltTabChord.send(false,held::contains,wire));expect(out);
        held.clear();held.add(91);check(!RemoteAltTabChord.send(false,held::contains,wire));expect(out);
        held.clear();held.add(9);check(!RemoteAltTabChord.send(false,held::contains,wire));expect(out);
        held.clear();
        boolean stopped=false;
        try {
            RemoteAltTabChord.send(true, held::contains, (code,down)->{
                wire.key(code,down);
                if(code==9&&down)throw new IllegalStateException("synthetic test interruption");
            });
        } catch(IllegalStateException expected){stopped=true;}
        check(stopped);expect(out,"18+","16+","9+","9-","16-","18-");
        System.out.println("PASS: foreground/explicit gate, virtual/other modifier refusal, claim down/up pairing, repeat/device/scope loss, existing modifiers, reverse chord and exception release");
    }
}
