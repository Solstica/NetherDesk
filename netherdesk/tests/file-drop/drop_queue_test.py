#!/usr/bin/env python3
"""Run plain Java policy and real SessionFiles with minimal Android adapter stubs.
Does not simulate Android DragEvent, provider IPC, permission or native network."""
from pathlib import Path
import subprocess
import tempfile
import sys
src=Path(sys.argv[1])/"apps/android/app/src/main/java/cn/crossdesk/mobile"
fixtures=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    (root/"cn/crossdesk/mobile").mkdir(parents=True)
    (root/"android/net").mkdir(parents=True)
    (root/"android/net/Uri.java").write_text("""package android.net;
public final class Uri { public String getLastPathSegment(){return "picked.txt";} }
""")
    package=root/"cn/crossdesk/mobile"
    (package/"L10n.java").write_text("""package cn.crossdesk.mobile;
final class L10n { static String tr(String v){return v;} static String format(String v, Object... a){return v;} }
""")
    (package/"SessionDocuments.java").write_text("""package cn.crossdesk.mobile;
import java.io.File;
final class SessionDocuments {
  static String safeName(String n){return n;}
  static final class Staged { final File file; final String name; Staged(File f,String n){file=f;name=n;} }
}
""")
    (package/"DropQueueTest.java").write_text("""package cn.crossdesk.mobile;
import java.io.File;
import java.util.*;
final class DropQueueTest {
  static void check(boolean yes){if(!yes)throw new AssertionError();}
  public static void main(String[]args){
    var prepared=new ArrayList<SessionFiles.Transfer>();
    var queue=new SessionFiles(prepared::add,s->{});
    var a=new SessionDocuments.Staged(new File("synthetic1"),"a");
    var b=new SessionDocuments.Staged(new File("synthetic2"),"b");
    check(queue.enqueueDropped(List.of(a,b)));
    check(queue.hasPendingDrop() && prepared.size()==1);
    check(prepared.get(0).staged==a && prepared.get(0).sending() && !prepared.get(0).retryable());
    queue.transfer(12,"a",0,true,null);
    queue.transfer(91,"other",1,true,null);
    check(prepared.size()==1);
    queue.pauseSending(true);
    queue.transfer(12,"a",1,true,null);
    check(prepared.size()==1 && queue.hasPendingDrop());
    check(!queue.enqueueDropped(List.of(a)));
    queue.pauseSending(false);
    check(prepared.size()==2 && prepared.get(1).staged==b);
    queue.preparationFailed("b");
    queue.retry(prepared.get(1)); // temporary drop cannot re-read expired grant
    check(prepared.size()==2 && !queue.hasPendingDrop());
    queue.enqueue(List.of(new android.net.Uri()));
    check(prepared.size()==3 && prepared.get(2).retryable());
    queue.preparationFailed("picked");
    queue.retry(prepared.get(2));
    check(prepared.size()==4); // existing picker retry unchanged
    queue.close();
    check(!queue.enqueueDropped(List.of(a)) && !queue.hasPendingDrop());
    System.out.println("PASS: production serial queue, IDs, pause/resume, drop no-retry, picker retry, closure");
  }
}
""")
    java=[str(x) for x in root.rglob("*.java")]+[str(src/"RemoteDropPolicy.java"),str(src/"SessionFiles.java"),str(fixtures/"RemoteDropPolicyTest.java")]
    subprocess.run(["javac","-encoding","UTF-8","-d",str(root),*java],check=True)
    for name in ["RemoteDropPolicyTest","DropQueueTest"]:
        subprocess.run(["java","-cp",str(root),"cn.crossdesk.mobile."+name],check=True)
