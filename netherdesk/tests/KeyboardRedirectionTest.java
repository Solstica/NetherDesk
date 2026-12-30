package cn.crossdesk.mobile;

import java.util.*;
import static cn.crossdesk.mobile.RemoteShortcutPolicy.*;

final class KeyboardRedirectionTest {
    private static void check(boolean x){if(!x)throw new AssertionError();}
    private static void expect(Ledger l,String... e){if(!l.out.equals(Arrays.asList(e)))throw new AssertionError(l.out);l.out.clear();}
    static final class Ledger implements RemoteShortcutLease.Edges {
        final RemoteShortcutLease lease=new RemoteShortcutLease();
        final Set<Integer> held=new LinkedHashSet<>(), physical=new HashSet<>();
        final List<String> out=new ArrayList<>();
        int failAt=-1;
        boolean down(int dev,int key,int vk,int mask){return lease.event(id(dev,key),vk,mask,true,false,0,allowed(vk,mask,false,false),this);}
        boolean repeatKey(int dev,int key,int vk,int mask){return lease.event(id(dev,key),vk,mask,true,false,1,allowed(vk,mask,false,false),this);}
        boolean up(int dev,int key){return lease.event(id(dev,key),0,0,false,true,0,false,this);}
        public boolean held(int vk){return held.contains(vk);}
        public boolean physicalOwner(int vk){return physical.contains(vk);}
        public void press(int vk){if(held.add(vk)){out.add(vk+"+");if(vk==failAt)throw new IllegalStateException();}}
        public void repeat(int vk){out.add(vk+"+");}
        public void releaseIfUnowned(int vk){if(!physical.contains(vk)&&!lease.owns(vk)&&held.remove(vk))out.add(vk+"-");}
        void physicalDown(int vk){physical.add(vk);press(vk);}
        void physicalUp(int vk){physical.remove(vk);releaseIfUnowned(vk);}
        void releaseDevice(int dev){lease.releaseDevice(dev);releaseUnowned();}
        void releaseUnowned(){List<Integer> order=new ArrayList<>(held);Collections.reverse(order);for(int vk:order)releaseIfUnowned(vk);}
        void disarm(){lease.clear();physical.clear();releaseUnowned();}
        static long id(int d,int k){return ((long)d<<32)|(k&0xffffffffL);}
    }
    public static void main(String[] args){
        // All 13 live-context predicates are independently necessary.
        boolean[] base={true,true,true,true,true,true,false,false,false,true,true,true,false};
        check(context(base));
        for(int i=0;i<base.length;i++){boolean[] b=base.clone();b[i]=!b[i];check(!context(b));}
        check(legacyEligible(true,false,true,false));
        check(!legacyEligible(false,false,true,false));check(!legacyEligible(true,true,true,false));
        check(!legacyEligible(true,false,false,false));check(!legacyEligible(true,false,true,true));
        int family=0;
        for(int k=0;k<256;k++) if(standardKey(k)) {
            for(int m:new int[]{CTRL,ALT,WIN,CTRL|SHIFT,ALT|SHIFT,WIN|SHIFT,WIN|CTRL,WIN|ALT}){
                check(allowed(k,m,false,false)==!localIme(k,m));family++;
            }
            check(!allowed(k,CTRL|ALT,false,false));
            check(!allowed(k,CTRL|ALT|WIN,false,false));
            check(!allowed(k,WIN,true,false));check(!allowed(k,ALT,false,true));
        }
        check(allowed(91,0,false,false));check(allowed(9,0,false,false));check(allowed(112,0,false,false));
        check(allowed(37,SHIFT,false,false));check(!allowed('A',0,false,false));
        check(!allowed('A',SHIFT,false,false));check(!allowed(27,0,false,false));
        check(!allowed(32,CTRL,false,false));check(!allowed(0,WIN,false,false));
        for(int k:new int[]{16,17,18,19,20,44,144,145,173,174,175})check(!allowed(k,WIN,false,false));
        check(exit(27,CTRL|ALT));check(secureAttention(46,CTRL|ALT));check(!allowed(46,CTRL|ALT,false,false));
        Ledger a=new Ledger();
        // Actual physical Win is owned across multiple shortcuts, no duplicate
        // key-down for the modifier or shell toggles on automatic repeat.
        check(a.down(1,1,91,WIN));check(a.lease.primaryModifiers(1)==WIN);check(a.lease.primaryModifiers(2)==0);
        for(int k:new int[]{'D','E','R','L'}){
            check(a.down(1,k,k,WIN));check(a.repeatKey(1,k,k,WIN));check(a.up(1,k));
        }
        check(a.up(1,1));expect(a,"91+","68+","68-","69+","69-","82+","82-","76+","76-","91-");
        check(a.held.isEmpty());
        // Alt actually down through Activity, repeated Tab, Alt released
        // before Tab: preserve real modifier ownership and consume matching up.
        a.physicalDown(18);check(a.down(1,9,9,ALT));check(a.repeatKey(1,9,9,ALT));
        a.physicalUp(18);check(a.repeatKey(1,9,9,0));check(a.up(1,9));
        expect(a,"18+","9+","9+","18-","9-");
        // OEM did not deliver Meta down; overlapping synthetic ownership.
        check(a.down(1,68,68,WIN));check(a.down(2,69,69,WIN));
        check(a.up(1,68));check(a.up(2,69));expect(a,"91+","68+","69+","68-","69-","91-");
        // Two devices same key: release first does not release second.
        check(a.down(1,9,9,ALT|SHIFT));check(a.down(2,9,9,ALT|SHIFT));
        a.releaseDevice(1);check(a.held.contains(9)&&a.held.contains(18)&&a.held.contains(16));
        a.releaseDevice(2);expect(a,"18+","16+","9+","9-","16-","18-");
        // Ctrl+Esc and Ctrl+Shift+Esc; no SAS or Ctrl+Alt+Esc claim.
        check(a.down(1,27,27,CTRL));check(a.up(1,27));
        check(a.down(1,27,27,CTRL|SHIFT));check(a.up(1,27));
        check(!a.down(1,46,46,CTRL|ALT));check(!a.down(1,27,27,CTRL|ALT));
        expect(a,"17+","27+","27-","17-","17+","16+","27+","27-","16-","17-");
        // A conflicting held modifier from another device is not silently
        // released or transformed into a different shortcut.
        a.physicalDown(17);check(!a.down(1,68,68,WIN));a.physicalUp(17);expect(a,"17+","17-");
        // Lost up followed by a new first-down repairs the prior ownership.
        check(a.down(1,9,9,ALT));check(a.down(1,9,9,ALT));check(a.up(1,9));
        expect(a,"18+","9+","9-","18-","18+","9+","9-","18-");
        check(!a.repeatKey(1,9,9,ALT));check(!a.up(1,9));expect(a);
        // Disarm/exception/device drop releases all edges, no orphan ownership.
        check(a.down(1,1,91,WIN));check(a.down(1,82,82,WIN));a.disarm();
        expect(a,"91+","82+","82-","91-");
        check(!a.up(1,82));check(a.held.isEmpty());
        a.failAt=9;try{a.down(1,9,9,ALT);throw new AssertionError();}catch(IllegalStateException expected){}
        a.disarm();expect(a,"18+","9+","9-","18-");
        a.failAt=-1;
        for(int i=0;i<64;i++)check(a.down(i+10,9,9,ALT));
        check(!a.down(100,9,9,ALT));a.disarm();expect(a,"18+","9+","9-","18-");
        System.out.println("PASS: 13 context predicates, 5 legacy gates, "+family+" generalized standard-key combinations, reserved/IME refusal, Meta holds, synthetic modifiers, multi-device ownership, repeat/up, lost up, disarm and exception cleanup");
    }
    private static boolean context(boolean[] b){
        return contextEligible(b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],b[8],b[9],b[10],b[11],b[12]);
    }
}
