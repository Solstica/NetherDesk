// SPDX-License-Identifier: GPL-3.0-only
// Independent Auto-route media menu for the exact integrated developer build.
// No script interpreter, data edits, network setup, credential access, elevation,
// service changes or process termination.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Security.Principal;
using System.ServiceProcess;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

internal sealed class LaunchRefusal : Exception {
    internal LaunchRefusal(string message):base(message){}
}
internal enum MediaMode { Baseline, Office, TightQueue, WeakLink }

internal sealed class ProfileChoice {
    internal MediaMode Mode;
    internal int CapKbps=8000;
    internal bool Trace;
}
internal static class ModeLauncher {
    // Same eight keys as netherdesk/NetherDesk-Profile.ps1 at 7dfebd4f...
    // Remove only from the child environment, not the user's current/global settings.
    internal static readonly string[] Keys={
        "NETHERDESK_OFFICE_RELAY_KBPS","NETHERDESK_OFFICE_RELAY_QUEUE",
        "NETHERDESK_OFFICE_TRACE","NETHERDESK_OFFICE_ENDPOINT","NETHERDESK_WAN_QUEUE",
        "NETHERDESK_LOW_BW_OFFICE","NETHERDESK_PRIVATE_TURN_URL",
        "NETHERDESK_PRIVATE_TURN_EXPIRY_UTC"
    };
    internal const string PackageHash="f0022aba4cfb5e987ad5d708458ca496610f25e5eabcf8e22fdb9223944abfa9";
    internal const string MutexName=@"Local\NetherDeskProfileLaunch";
    internal static void Need(bool ok,string reason){if(!ok)throw new LaunchRefusal(reason);}

    internal static Dictionary<string,string> Build(ProfileChoice choice) {
        Need(choice!=null,"No media profile selected.");
        Need(choice.CapKbps>=1000&&choice.CapKbps<=20000,"Office ceiling must be 1000-20000 kbps.");
        Need(choice.Mode==MediaMode.Office||choice.CapKbps==8000,"Custom ceiling is only valid for Office.");
        var env=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
        switch(choice.Mode){
            case MediaMode.Baseline:break;
            case MediaMode.Office:env[Keys[0]]=choice.CapKbps.ToString(CultureInfo.InvariantCulture);break;
            case MediaMode.TightQueue:env[Keys[1]]="1";break;
            case MediaMode.WeakLink:env[Keys[5]]="1";break;
            default:throw new LaunchRefusal("Invalid media profile.");
        }
        if(choice.Trace)env[Keys[2]]="1";
        // Auto route deliberately has no private TURN or overlay changes.
        // Never add endpoint traces, combine media modes, or force relay/P2P.
        return env;
    }
    internal static void Apply(ProcessStartInfo info,ProfileChoice choice) {
        Need(!info.UseShellExecute,"Direct child environment is required.");
        var desired=Build(choice);
        foreach(string key in Keys)info.EnvironmentVariables.Remove(key);
        foreach(var item in desired)info.EnvironmentVariables[item.Key]=item.Value;
    }
    internal static ProcessStartInfo Prepare(string exe,ProfileChoice choice) {
        var info=new ProcessStartInfo(exe);
        info.WorkingDirectory=Path.GetDirectoryName(exe);
        info.Arguments=String.Empty;
        info.UseShellExecute=false;
        Apply(info,choice);
        return info;
    }

    static string Next(TextReader input,string prompt,TextWriter output) {
        output.Write(prompt);output.Flush();
        string value=input.ReadLine();
        return value==null?null:value.Trim();
    }
    internal static ProfileChoice Select(TextReader input,TextWriter output) {
        output.WriteLine("1  Baseline   - normal media policy (recommended for P2P)");
        output.WriteLine("2  Office     - TURN video ceiling, default 8000 kbps");
        output.WriteLine("3  TightQueue - TURN congestion pre-encode admission");
        output.WriteLine("4  WeakLink   - extreme low-bitrate TURN guard; may reduce detail");
        output.WriteLine("Q  Quit");
        output.WriteLine("Route: Auto only (existing ID P2P/TURN selection).");
        output.WriteLine("Modes do not force direct connections or guarantee more bandwidth.");
        string value=Next(input,"Media profile [1]: ",output);
        if(value==null||String.Equals(value,"q",StringComparison.OrdinalIgnoreCase))return null;
        var choice=new ProfileChoice();
        switch(value){
            case "":case "1":choice.Mode=MediaMode.Baseline;break;
            case "2":
                choice.Mode=MediaMode.Office;
                string cap=Next(input,"Video ceiling kbps [8000]: ",output);
                if(cap==null)return null;
                if(cap.Length>0){
                    int parsed;
                    Need(Int32.TryParse(cap,NumberStyles.None,CultureInfo.InvariantCulture,out parsed),
                        "Invalid video ceiling.");
                    choice.CapKbps=parsed;
                }
                break;
            case "3":choice.Mode=MediaMode.TightQueue;break;
            case "4":choice.Mode=MediaMode.WeakLink;break;
            default:throw new LaunchRefusal("Choose one media profile 1-4 or Q.");
        }
        string trace=Next(input,"Enable local numeric diagnostics? [y/N]: ",output);
        if(trace==null)return null;
        if(String.Equals(trace,"y",StringComparison.OrdinalIgnoreCase))choice.Trace=true;
        else Need(trace.Length==0||String.Equals(trace,"n",StringComparison.OrdinalIgnoreCase),"Choose Y or N.");
        Build(choice);
        output.WriteLine("Selected: "+choice.Mode+", route=Auto, trace="+(choice.Trace?"ON":"OFF"));
        if(choice.Mode==MediaMode.Office)output.WriteLine("Office ceiling: "+choice.CapKbps+" kbps (not a minimum rate).");
        output.WriteLine("Close the existing NetherDesk normally only with reliable local/backup access.");
        string confirm=Next(input,"I have safe backup access and NetherDesk is closed. Launch? [y/N]: ",output);
        if(confirm==null||!String.Equals(confirm,"y",StringComparison.OrdinalIgnoreCase))return null;
        return choice;
    }
    internal static void NeedOrdinaryUser() {
        using(var id=WindowsIdentity.GetCurrent())
            Need(id.User!=null&&!id.IsSystem&&!new WindowsPrincipal(id).IsInRole(WindowsBuiltInRole.Administrator),
                "Run as your normal non-elevated Windows account.");
    }
    static string HexHash(Stream stream) {
        using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-","").ToLowerInvariant();
    }
    internal static string VerifyPackage(string root) {
        Need(!String.IsNullOrWhiteSpace(root)&&Regex.IsMatch(root,@"^[A-Za-z]:\\"),
            "Specify the local integrated portable folder.");
        root=Path.GetFullPath(root).TrimEnd('\\');
        Need(Regex.IsMatch(root,@"^[A-Za-z]:\\[^\\]"),"Invalid package directory.");
        var drive=new DriveInfo(Path.GetPathRoot(root));
        Need(drive.DriveType==DriveType.Fixed&&drive.DriveFormat=="NTFS","Use a local fixed NTFS drive.");
        for(var d=new DirectoryInfo(root);d!=null;d=d.Parent)
            Need(d.Exists&&(d.Attributes&FileAttributes.ReparsePoint)==0,"Package directory is missing or linked.");
        string exe=Path.Combine(root,"CrossDesk.exe");
        Need(File.Exists(exe)&&(File.GetAttributes(exe)&FileAttributes.ReparsePoint)==0,
            "The pinned CrossDesk.exe was not found.");
        using(var f=new FileStream(exe,FileMode.Open,FileAccess.Read,FileShare.Read))
            Need(HexHash(f)==PackageHash,"This launcher only supports the exact integrated developer EXE.");
        // File bytes only; do not touch data, identity, or Zone.Identifier.
        return exe;
    }
    internal static void NeedStopped() {
        foreach(string name in new[]{"CrossDesk","crossdesk_service","crossdesk_session_helper","crossdesk_privacy_cursor_helper"}) {
            var processes=Process.GetProcessesByName(name);
            try{Need(processes.Length==0,"Another CrossDesk/NetherDesk process is running. Nothing was stopped.");}
            finally{foreach(var p in processes)p.Dispose();}
        }
        var services=ServiceController.GetServices();
        try{Need(!services.Any(s=>String.Equals(s.ServiceName,"CrossDeskService",StringComparison.OrdinalIgnoreCase)),
            "Portable A/B mode requires no CrossDeskService registration. No service was changed.");}
        finally{foreach(var s in services)s.Dispose();}
    }
    internal sealed class LaunchLease:IDisposable {
        Mutex mutex;
        bool held;
        internal LaunchLease() {
            mutex=new Mutex(false,MutexName);
            try {
                try{held=mutex.WaitOne(0);}
                catch(AbandonedMutexException){held=true;throw new LaunchRefusal("Previous launcher abandoned its lock; no process started.");}
                Need(held,"Another NetherDesk launcher already holds the lock.");
            } catch {Dispose();throw;}
        }
        public void Dispose(){
            if(mutex==null)return;
            if(held)mutex.ReleaseMutex();
            mutex.Dispose();mutex=null;held=false;
        }
    }
    internal static void Start(string root,ProfileChoice choice,TextWriter output) {
        // The same named mutex as the previous launcher; still keep the
        // application's independent native single-instance protection.
        using(var lease=new LaunchLease()) {
            NeedStopped();
            string exe=VerifyPackage(root);
            NeedStopped();
            var info=Prepare(exe,choice);
            using(var process=Process.Start(info)){
                Need(process!=null,"Windows did not return a process.");
                output.WriteLine("PID="+process.Id+", media="+choice.Mode+", route=Auto, trace="+(choice.Trace?"ON":"OFF"));
                output.WriteLine("Process created. This is NOT proof that the main window is ready.");
                if(process.WaitForExit(3000))
                    throw new LaunchRefusal("Child exited within 3 seconds, code 0x"+
                        process.ExitCode.ToString("X8",CultureInfo.InvariantCulture)+". No new launch attempted.");
                output.WriteLine("Process still active after 3 seconds; verify the actual NetherDesk window.");
            }
        }
    }
}
internal static class MenuProgram {
    static void Usage(){
        Console.WriteLine("NetherDesk integrated Auto media launcher (unsigned developer utility)");
        Console.WriteLine("Double-click to select a mode. This is only for the pinned integrated build.");
        Console.WriteLine("Optional: NetherDesk-Modes.exe --portable-root <absolute folder>");
        Console.WriteLine("No PowerShell, private TURN credentials, proxy/VPN setup or global settings changes.");
    }
    public static int Main(string[] args){
        bool pause=args.Length==0;
        int exit=1;
        try{
            if(args.Length==1&&args[0]=="--help"){Usage();return 0;}
            Usage();
            ModeLauncher.NeedOrdinaryUser();
            string root;
            if(args.Length==0){
                string sibling=AppDomain.CurrentDomain.BaseDirectory;
                root=File.Exists(Path.Combine(sibling,"CrossDesk.exe"))?sibling:
                    Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile),
                        "Downloads","NetherDesk-win-x64-integrated-dev");
            } else {
                ModeLauncher.Need(args.Length==2&&args[0]=="--portable-root","Unsupported option; four Auto media modes only.");
                root=args[1];
            }
            ModeLauncher.VerifyPackage(root);
            Console.WriteLine("Pinned folder: "+Path.GetFullPath(root));
            ProfileChoice choice=ModeLauncher.Select(Console.In,Console.Out);
            if(choice==null){Console.WriteLine("Cancelled. No process started.");exit=0;}
            else{
                ModeLauncher.Start(root,choice,Console.Out);exit=0;
            }
        }catch(LaunchRefusal e){Console.WriteLine("REFUSED: "+e.Message);}
        catch(Exception e){Console.WriteLine("STOP: "+e.GetType().Name+" HRESULT=0x"+e.HResult.ToString("X8",CultureInfo.InvariantCulture));}
        if(pause){Console.WriteLine("Press Enter to close this launcher only.");Console.ReadLine();}
        return exit;
    }
}
