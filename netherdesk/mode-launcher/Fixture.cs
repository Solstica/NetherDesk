// Benign tests of the native launcher's real menu, process environment and guards.
// No remote host, data, credentials, VPN, or service installation.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Threading;

internal static class LauncherFixture {
    static void Need(bool ok,string msg){if(!ok)throw new Exception(msg);}
    static void Reject(Action a){
        bool refused=false;
        try{a();}catch(LaunchRefusal){refused=true;}
        Need(refused,"Expected a safe refusal.");
    }
    static string Serialize(Dictionary<string,string> env) {
        return String.Join(";",env.OrderBy(x=>x.Key,StringComparer.Ordinal).Select(x=>x.Key+"="+x.Value));
    }
    static ProfileChoice TestMenu(string text){
        return ModeLauncher.Select(new StringReader(text),new StringWriter(CultureInfo.InvariantCulture));
    }
    public static int Main(){
        ModeLauncher.NeedOrdinaryUser();
        var root=AppDomain.CurrentDomain.BaseDirectory;
        var folder=Path.Combine(root,"benign launch \u6D4B\u8BD5");
        Directory.CreateDirectory(folder);
        string stub=Path.Combine(folder,"profile-stub.exe");
        File.Copy(Path.Combine(root,"profile-stub.exe"),stub);
        string marker=Path.Combine(folder,"profile-fixture-result.txt");
        var lines=File.ReadAllLines(Path.Combine(root,"profiles.expected.tsv"));
        var sourceExpected=new Dictionary<string,string>(StringComparer.Ordinal);
        foreach(string line in lines){
            var parts=line.Split(new[]{'\t'},3);
            Need(parts.Length==3,"Malformed pinned PS profile fixture.");
            sourceExpected.Add(parts[0]+"|"+parts[1],parts[2]);
        }
        Need(sourceExpected.Count==8,"Expected all 8 Auto trace/mode profiles.");
        var prior=new Dictionary<string,string>();
        foreach(string k in ModeLauncher.Keys){
            prior[k]=Environment.GetEnvironmentVariable(k);
            Environment.SetEnvironmentVariable(k.ToLowerInvariant(),"synthetic-stale");
        }
        const string unrelated="NETHERDESK_FIXTURE_UNRELATED";
        string priorOther=Environment.GetEnvironmentVariable(unrelated);
        Environment.SetEnvironmentVariable(unrelated,"preserved-marker");
        try {
            foreach(MediaMode mode in Enum.GetValues(typeof(MediaMode))){
                foreach(bool trace in new[]{false,true}){
                    var p=new ProfileChoice{Mode=mode,Trace=trace};
                    string expected=sourceExpected[mode+"|"+(trace?"1":"0")];
                    Need(Serialize(ModeLauncher.Build(p))==expected,"Native profile differs from pinned production PowerShell profile.");
                    var start=ModeLauncher.Prepare(stub,p);
                    Need(!start.UseShellExecute&&start.Arguments.Length==0&&
                        start.WorkingDirectory==folder&&start.FileName==stub,"Incorrect child startup path.");
                    foreach(string k in ModeLauncher.Keys)
                        Need(start.EnvironmentVariables[k]==(ModeLauncher.Build(p).ContainsKey(k)?ModeLauncher.Build(p)[k]:null),
                            "Stale project key or mixed profile.");
                    Need(start.EnvironmentVariables[unrelated]=="preserved-marker","Unrelated environment changed.");
                    if(File.Exists(marker))File.Delete(marker); // synthetic fixture only
                    using(var child=Process.Start(start)){
                        Need(child.WaitForExit(15000)&&child.ExitCode==0,"Benign actual child failed.");
                    }
                    // The stub independently read its actual environment and cwd.
                    var observed=File.ReadAllLines(marker);
                    Need(observed.Length==3&&observed[0]=="CWD_OK"&&observed[1]==expected&&
                        observed[2]=="preserved-marker","Actual Windows child environment mismatch.");
                    foreach(string k in ModeLauncher.Keys)
                        Need(Environment.GetEnvironmentVariable(k)=="synthetic-stale","Parent environment mutated.");
                }
            }
        } finally {
            foreach(var item in prior)Environment.SetEnvironmentVariable(item.Key,item.Value);
            Environment.SetEnvironmentVariable(unrelated,priorOther);
        }

        var baseline=TestMenu("\n\nY\n");
        Need(baseline.Mode==MediaMode.Baseline&&!baseline.Trace&&baseline.CapKbps==8000,"Wrong menu defaults.");
        var office=TestMenu("2\n1000\nY\nY\n");
        Need(office.Mode==MediaMode.Office&&office.CapKbps==1000&&office.Trace,"Office minimum/trace wrong.");
        Need(TestMenu("2\n20000\nN\nY\n").CapKbps==20000,"Office maximum wrong.");
        Need(TestMenu("2\n\n\nY\n").CapKbps==8000,"Office default wrong.");
        Need(TestMenu("3\n\nY\n").Mode==MediaMode.TightQueue&&TestMenu("4\n\nY\n").Mode==MediaMode.WeakLink,"Mode selection wrong.");
        Need(TestMenu("q\n")==null&&TestMenu("1\n\nN\n")==null&&TestMenu("")==null,"Cancel must be harmless.");
        Reject(delegate{TestMenu("2\n999\n\nY\n");});
        Reject(delegate{TestMenu("2\n20001\n\nY\n");});
        Reject(delegate{TestMenu("2\nnan\n\nY\n");});
        Reject(delegate{TestMenu("5\n");});
        Reject(delegate{TestMenu("1\nmaybe\nY\n");});
        Reject(delegate{ModeLauncher.Build(new ProfileChoice{Mode=MediaMode.Baseline,CapKbps=9000});});
        Reject(delegate{ModeLauncher.Build(new ProfileChoice{Mode=(MediaMode)17});});
        Console.WriteLine("PASS exact pinned PS vs managed mode profiles (8), real benign child env/cwd, all stale keys removed, parent/unrelated unchanged, menus and cap boundaries.");

        // Real ordinary-user read-only service/process query, with no registered
        // CrossDeskService or remote application. Then exercise busy contention.
        ModeLauncher.NeedStopped();
        var ready=new ManualResetEvent(false);var release=new ManualResetEvent(false);
        var thread=new Thread(delegate(){
            using(var lease=new ModeLauncher.LaunchLease()){ready.Set();release.WaitOne();}
        });
        thread.Start();
        try {
            Need(ready.WaitOne(5000),"Synthetic mutex not acquired.");
            Reject(delegate{using(var lease=new ModeLauncher.LaunchLease()){}});
        } finally {release.Set();thread.Join();}
        using(var lease=new ModeLauncher.LaunchLease()){}
        ready.Dispose();release.Dispose();

        // A short-lived benign executable with CrossDesk.exe basename verifies
        // the real process-enumeration guard. It has no network functionality.
        string busyFolder=Path.Combine(root,"busy fixture");Directory.CreateDirectory(busyFolder);
        string busyExe=Path.Combine(busyFolder,"CrossDesk.exe");
        File.Copy(stub,busyExe);
        var busyStart=new ProcessStartInfo(busyExe,"--hold");
        busyStart.UseShellExecute=false;busyStart.WorkingDirectory=busyFolder;
        using(var busy=Process.Start(busyStart)){
            Need(!busy.HasExited,"Benign process exited too early.");
            Reject(ModeLauncher.NeedStopped);
            Need(busy.WaitForExit(10000)&&busy.ExitCode==0,"Benign process must exit on its own.");
        }
        ModeLauncher.NeedStopped();
        var launch=new ProcessStartInfo(Path.Combine(root,"NetherDesk-Modes.exe"),
            "--portable-root \""+busyFolder+"\"");
        launch.UseShellExecute=false;
        using(var child=Process.Start(launch)){
            Need(child.WaitForExit(10000)&&child.ExitCode==1,"Actual launcher did not reject wrong package.");
        }
        Need(!File.Exists(Path.Combine(busyFolder,"profile-fixture-result.txt")),"Wrong package launched unexpectedly.");
        Console.WriteLine("PASS read-only normal account guards, same-name mutex, benign busy process untouched and actual wrong-package entry refused.");
        return 0;
    }
}
