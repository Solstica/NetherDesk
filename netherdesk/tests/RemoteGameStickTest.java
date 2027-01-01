package cn.crossdesk.mobile;

final class RemoteGameStickTest {
    static int checks;
    static void require(boolean ok, String what) {
        checks++;
        if (!ok) throw new AssertionError(what);
    }
    static void mask(float x,float y,int expected,int mode) {
        require(RemoteGameStick.mask(x,y,25,mode,0)==expected, "direction");
    }
    public static void main(String[] args) {
        int up=RemoteGameStick.UP,left=RemoteGameStick.LEFT,down=RemoteGameStick.DOWN,right=RemoteGameStick.RIGHT;
        int[] octants={right,right|down,down,down|left,left,left|up,up,up|right};
        for (int i=0;i<8;i++) {
            double a=Math.PI*i/4;
            mask((float)Math.cos(a),(float)Math.sin(a),octants[i],8);
        }
        mask(1,.2f,right,4);mask(.2f,1,down,4);mask(-1,-.2f,left,4);mask(-.2f,-1,up,4);
        mask(0,0,0,8);mask(.16f,.16f,0,8);mask(.25f,0,0,8);
        require(RemoteGameStick.mask(.24f,0,25,8,right)==right,"release hysteresis");
        require(RemoteGameStick.mask(.19f,0,25,8,right)==0,"release inside dead zone");
        require(RemoteGameStick.mask(.4f,0,50,8,0)==0,"50 percent dead zone");
        require(RemoteGameStick.mask(.15f,0,10,8,0)==right,"10 percent dead zone");
        require(RemoteGameStick.mask(Float.NaN,0,25,8,0)==0,"NaN");
        require(RemoteGameStick.mask(0,Float.POSITIVE_INFINITY,25,8,0)==0,"infinity");
        require(RemoteGameStick.mask(1,0,4,8,0)==0,"reject invalid dead zone");
        require(RemoteGameStick.mask(1,0,25,7,0)==0,"reject invalid mode");
        for (int m:octants) {
            float x=RemoteGameStick.x(m),y=RemoteGameStick.y(m);
            require((x<0)==((m&left)!=0)&&(x>0)==((m&right)!=0),"wire horizontal");
            require((y<0)==((m&up)!=0)&&(y>0)==((m&down)!=0),"wire vertical");
        }
        // Exhaustively cover the production context predicate, not OEM dispatch.
        for (int m=0;m<8192;m++) {
            boolean[] b=new boolean[13]; for(int i=0;i<13;i++) b[i]=(m&(1<<i))!=0;
            boolean expected=b[0]&&b[1]&&b[2]&&b[3]&&!b[4]&&b[5]&&!b[6]&&!b[7]
                &&!b[8]&&!b[9]&&!b[10]&&!b[11]&&b[12];
            require(RemoteGameStick.canInput(b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],
                b[8],b[9],b[10],b[11],b[12])==expected,"game context");
        }
        System.out.println("PASS RemoteGameStick: "+checks+" direction/hysteresis/context checks");
    }
}
