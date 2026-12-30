package cn.crossdesk.mobile;

import java.util.Arrays;
import static cn.crossdesk.mobile.WorkstationPolicy.Quick.*;
import static cn.crossdesk.mobile.WorkstationPolicy.Presence.*;

final class WorkstationPolicyTest {
    private static void check(boolean x){if(!x)throw new AssertionError();}
    public static void main(String[] args){
        check(Arrays.equals(WorkstationPolicy.Quick.values(),
                new WorkstationPolicy.Quick[]{DISPLAY,MODE,QUALITY,KEYBOARD,FILES,DISCONNECT}));
        check(WorkstationPolicy.columns(false)==3 && WorkstationPolicy.columns(true)==6);
        int gates=0;
        for(boolean live:new boolean[]{false,true})
        for(boolean fixed:new boolean[]{false,true})
        for(boolean view:new boolean[]{false,true})
        for(boolean game:new boolean[]{false,true}){
            check(WorkstationPolicy.enabled(DISPLAY,live,fixed,view,game)==(live&&!fixed));
            check(WorkstationPolicy.enabled(MODE,live,fixed,view,game)==live);
            check(WorkstationPolicy.enabled(QUALITY,live,fixed,view,game)==live);
            check(WorkstationPolicy.enabled(KEYBOARD,live,fixed,view,game)==(live&&!view&&!game));
            check(WorkstationPolicy.enabled(FILES,live,fixed,view,game)==(live&&!view));
            check(WorkstationPolicy.enabled(DISCONNECT,live,fixed,view,game)==live);
            gates+=6;
        }
        check(!WorkstationPolicy.DEFAULT_AUTO_CLIPBOARD);
        check(WorkstationPolicy.presence(false,false,true,0L,1,60000)==UNKNOWN);
        check(WorkstationPolicy.presence(true,true,true,0L,1,60000)==UNKNOWN);
        check(WorkstationPolicy.presence(true,false,null,null,1,60000)==UNKNOWN);
        check(WorkstationPolicy.presence(true,false,true,null,1,60000)==UNKNOWN);
        check(WorkstationPolicy.presence(true,false,false,0L,59999,60000)==OFFLINE);
        check(WorkstationPolicy.presence(true,false,true,0L,59999,60000)==ONLINE);
        check(WorkstationPolicy.presence(true,false,true,0L,60000,60000)==UNKNOWN);
        check(WorkstationPolicy.presence(true,false,false,0L,60000,60000)==UNKNOWN);
        check(WorkstationPolicy.presence(true,false,true,4L,3,60000)==UNKNOWN);
        System.out.println("PASS: "+gates+" capability/action gates; 3/6-column layout; manual clipboard default; 9 presence cases");
    }
}
