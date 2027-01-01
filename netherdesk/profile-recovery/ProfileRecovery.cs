// SPDX-License-Identifier: GPL-3.0-only
// Standalone Windows profile copy recovery. No network, shell, script engine,
// service changes, elevation, credential decoding, or deletion.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.AccessControl;
using System.Security.Cryptography;
using System.Security.Principal;
using System.ServiceProcess;
using System.Text;
using System.Text.RegularExpressions;
using Microsoft.Win32.SafeHandles;

internal sealed class Refusal : Exception {
    internal Refusal(string reason) : base(reason) {}
}

internal static class ProfileMigration {
    internal static readonly string[] Required = {
        "config.ini", @"trusted-devices\devices.json", @"trusted-devices\identity.json",
        "server_identities.json", "secure_cache_v3.enc"
    };
    internal const string PackageHash="f0022aba4cfb5e987ad5d708458ca496610f25e5eabcf8e22fdb9223944abfa9";
    internal static void Need(bool condition,string reason) {if(!condition)throw new Refusal(reason);}
    internal static SecurityIdentifier User {
        get {using(var id=WindowsIdentity.GetCurrent())return id.User;}
    }
    internal static void NeedOrdinaryUser() {
        using(var id=WindowsIdentity.GetCurrent()) {
            Need(id.User!=null && !id.IsSystem &&
                !new WindowsPrincipal(id).IsInRole(WindowsBuiltInRole.Administrator),
                "Use your normal, non-elevated Windows account.");
        }
    }

    // Open real filesystem objects with the no-follow flag, verify actual file
    // identity/owner at the handle, deny concurrent writes/deletes while reading.
    [StructLayout(LayoutKind.Sequential)]
    struct FileInfoNative {
        public uint Attributes,CreatedLow,CreatedHigh,AccessLow,AccessHigh,WriteLow,WriteHigh;
        public uint Volume,SizeHigh,SizeLow,Links,IndexHigh,IndexLow;
    }
    [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)]
    struct StreamData {
        public long Size;
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=296)]public string Name;
    }
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern SafeFileHandle CreateFileW(string path,uint access,uint share,
        IntPtr security,uint creation,uint flags,IntPtr template);
    [StructLayout(LayoutKind.Sequential)]
    struct SecurityAttributes {
        public int Length;
        public IntPtr Descriptor;
        [MarshalAs(UnmanagedType.Bool)] public bool Inherit;
    }
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool CreateDirectoryW(string path,ref SecurityAttributes security);
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool GetFileInformationByHandle(SafeFileHandle handle,out FileInfoNative info);
    [DllImport("advapi32.dll",SetLastError=true)]
    static extern uint GetSecurityInfo(SafeFileHandle handle,int type,uint requested,
        out IntPtr owner,out IntPtr group,out IntPtr dacl,out IntPtr sacl,out IntPtr descriptor);
    [DllImport("kernel32.dll")]static extern IntPtr LocalFree(IntPtr ptr);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern IntPtr FindFirstStreamW(string path,int level,out StreamData stream,uint flags);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool FindNextStreamW(IntPtr find,out StreamData stream);
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool FindClose(IntPtr find);

    static void CheckHandleOwner(SafeFileHandle h) {
        IntPtr owner,group,dacl,sacl,descriptor;
        var code=GetSecurityInfo(h,1,1,out owner,out group,out dacl,out sacl,out descriptor);
        try {
            Need(code==0 && owner!=IntPtr.Zero,"Cannot verify current owner.");
            Need(new SecurityIdentifier(owner).Equals(User),"A profile object is not owned by this Windows user.");
        } finally {if(descriptor!=IntPtr.Zero)LocalFree(descriptor);}
    }
    static void CheckStreams(string path) {
        StreamData stream;
        IntPtr find=FindFirstStreamW(path,0,out stream,0);
        if(find==new IntPtr(-1)) {
            Need(Marshal.GetLastWin32Error()==38,"Cannot verify alternate NTFS streams.");
            return;
        }
        try {
            do {
                Need(String.Equals(stream.Name,"::$DATA",StringComparison.Ordinal),
                    "A named NTFS stream exists; no stream was discarded.");
            } while(FindNextStreamW(find,out stream));
            Need(Marshal.GetLastWin32Error()==38,"Cannot finish checking NTFS streams.");
        } finally {FindClose(find);}
    }
    static SafeFileHandle OpenPlain(string path,bool directory,bool requireOwner) {
        const uint READ_CONTROL=0x20000,GENERIC_READ=0x80000000,
            READ_SHARE=1,WRITE_SHARE=2,OPEN_EXISTING=3,
            OPEN_REPARSE=0x00200000,BACKUP_SEMANTICS=0x02000000;
        SafeFileHandle h=CreateFileW(path,READ_CONTROL|(directory?0:GENERIC_READ),
            directory?READ_SHARE|WRITE_SHARE:READ_SHARE,IntPtr.Zero,OPEN_EXISTING,
            OPEN_REPARSE|(directory?BACKUP_SEMANTICS:0),IntPtr.Zero);
        try {
            Need(!h.IsInvalid,"Cannot open a profile object for safe inspection.");
            FileInfoNative info;
            Need(GetFileInformationByHandle(h,out info),"Cannot inspect a profile handle.");
            Need((info.Attributes&0x400)==0 &&
                ((info.Attributes&0x10)!=0)==directory,"A profile object is a reparse point or wrong type.");
            Need(directory||info.Links==1,"A profile file has multiple hard links.");
            if(requireOwner)CheckHandleOwner(h);
            return h;
        } catch {h.Dispose();throw;}
    }
    internal static void CheckDirectory(string path,bool requireOwner) {
        using(var h=OpenPlain(path,true,requireOwner))CheckStreams(path);
    }
    internal static FileStream OpenRead(string path,bool requireOwner,bool rejectStreams) {
        var h=OpenPlain(path,false,requireOwner);
        try {
            if(rejectStreams)CheckStreams(path);
            return new FileStream(h,FileAccess.Read,65536,false);
        } catch {h.Dispose();throw;}
    }

    internal static string LocalDirectory(string path) {
        Need(!String.IsNullOrWhiteSpace(path) && Regex.IsMatch(path,@"^[A-Za-z]:\\"),
            "Specify an absolute local NTFS directory.");
        string full=Path.GetFullPath(path).TrimEnd('\\');
        Need(Regex.IsMatch(full,@"^[A-Za-z]:\\[^\\]"),"Drive root is not a portable package.");
        var drive=new DriveInfo(Path.GetPathRoot(full));
        Need(drive.DriveType==DriveType.Fixed && drive.DriveFormat=="NTFS",
            "A local fixed NTFS drive is required.");
        // Check ancestors without adopting/changing them. Sharing/reparse
        // directories (including cloud redirect folders) are not followed.
        for(var d=new DirectoryInfo(full);d!=null;d=d.Parent) {
            Need(d.Exists && (d.Attributes&FileAttributes.ReparsePoint)==0,
                "A package path is absent or passes through a reparse point.");
        }
        return full;
    }
    internal static DirectorySecurity NewDirectoryAcl() {
        var sec=new DirectorySecurity();sec.SetOwner(User);
        sec.SetAccessRuleProtection(true,false);
        sec.AddAccessRule(new FileSystemAccessRule(User,FileSystemRights.FullControl,
            InheritanceFlags.ContainerInherit|InheritanceFlags.ObjectInherit,
            PropagationFlags.None,AccessControlType.Allow));
        return sec;
    }
    internal static FileSecurity NewFileAcl() {
        var sec=new FileSecurity();sec.SetOwner(User);
        sec.SetAccessRuleProtection(true,false);
        sec.AddAccessRule(new FileSystemAccessRule(User,FileSystemRights.FullControl,
            AccessControlType.Allow));
        return sec;
    }
    internal static void NeedPrivate(string path,bool directory) {
        using(var h=OpenPlain(path,directory,true)) {
            CheckStreams(path);
            FileSystemSecurity sec=directory?
                (FileSystemSecurity)Directory.GetAccessControl(path,AccessControlSections.Owner|AccessControlSections.Access):
                File.GetAccessControl(path,AccessControlSections.Owner|AccessControlSections.Access);
            Need(sec.GetOwner(typeof(SecurityIdentifier)).Equals(User) && sec.AreAccessRulesProtected,
                "The staging ACL owner or protection was not verified.");
            var rules=sec.GetAccessRules(true,true,typeof(SecurityIdentifier));
            Need(rules.Count>0,"The staging ACL is missing.");
            foreach(FileSystemAccessRule rule in rules) {
                Need(rule.IdentityReference.Equals(User) && rule.AccessControlType==AccessControlType.Allow &&
                     (rule.FileSystemRights&FileSystemRights.FullControl)==FileSystemRights.FullControl,
                     "The staging ACL is not current-user-only full access.");
            }
        }
    }
    internal static bool PathAvailable(string path) {
        // Existence helpers can return false on permission or path errors.
        // Treat only a verified not-found result as free.
        try {File.GetAttributes(path);return false;}
        catch(FileNotFoundException){return true;}
        catch(DirectoryNotFoundException){return true;}
    }
    internal static void NewPrivateDirectory(string path) {
        Need(PathAvailable(path),"Staging path already exists.");
        byte[] bytes=NewDirectoryAcl().GetSecurityDescriptorBinaryForm();
        var pin=GCHandle.Alloc(bytes,GCHandleType.Pinned);
        try {
            var sec=new SecurityAttributes{Length=Marshal.SizeOf(typeof(SecurityAttributes)),
                Descriptor=pin.AddrOfPinnedObject(),Inherit=false};
            // Native creation is exclusive: never adopt an existing directory
            // if a racing creator arrives after the initial existence test.
            Need(CreateDirectoryW(path,ref sec),"Cannot create a new private staging directory.");
        } finally {pin.Free();}
        NeedPrivate(path,true);
    }
    internal sealed class Slots {
        internal string Stage,Backup,Failed;
    }
    internal static Slots ChooseSlots(string root,Func<string> nextSuffix) {
        for(int i=0;i<128;i++) {
            string suffix=nextSuffix();
            Need(Regex.IsMatch(suffix,@"^[0-9a-f]{3}$"),"Invalid staging slot.");
            // Every name is exactly as long as "data": no leaf path grows.
            // Keep all three in the same directory and same NTFS volume.
            var slots=new Slots{Stage=Path.Combine(root,"s"+suffix),
                Backup=Path.Combine(root,"b"+suffix),Failed=Path.Combine(root,"f"+suffix)};
            if(PathAvailable(slots.Stage)&&PathAvailable(slots.Backup)&&PathAvailable(slots.Failed))
                return slots;
        }
        throw new Refusal("No unused short staging slot; no profile was changed.");
    }
    internal static FileStream NewPrivateFile(string path) {
        return new FileStream(path,FileMode.CreateNew,FileSystemRights.FullControl,
            FileShare.None,65536,FileOptions.WriteThrough,NewFileAcl());
    }
    internal static string Hash(Stream f) {
        using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(f)).Replace("-","").ToLowerInvariant();
    }
    internal static string FileHash(string path) {
        using(var f=OpenRead(path,true,true))return Hash(f);
    }
    internal static void VerifyPackage(string root) {
        string exe=Path.Combine(root,"CrossDesk.exe");
        // The downloaded executable may carry a normal Zone.Identifier. We
        // never remove it. Only the exact code bytes are identified; data
        // files, unlike the EXE, reject alternate streams to avoid data loss.
        using(var f=OpenRead(exe,false,false))
            Need(String.Equals(Hash(f),PackageHash,StringComparison.Ordinal),
                "This is not the exact integrated developer package.");
    }
    internal sealed class Entry {
        internal string Rel,Hash;
        internal bool Directory;
    }
    internal static SortedDictionary<string,Entry> Inventory(string root,bool hashFiles,bool requirePrivate) {
        var map=new SortedDictionary<string,Entry>(StringComparer.OrdinalIgnoreCase);
        var stack=new Stack<string>();stack.Push(root);
        while(stack.Count>0) {
            string dir=stack.Pop();
            if(requirePrivate)NeedPrivate(dir,true);else CheckDirectory(dir,true);
            foreach(string path in Directory.EnumerateFileSystemEntries(dir)) {
                var attr=File.GetAttributes(path);
                Need((attr&FileAttributes.ReparsePoint)==0,"A reparse point exists in the data tree.");
                string rel=path.Substring(root.Length+1);
                Need(rel.Length>0&&!rel.Contains(":")&&!map.ContainsKey(rel),"Invalid or duplicate profile path.");
                bool isDir=(attr&FileAttributes.Directory)!=0;
                var e=new Entry{Rel=rel,Directory=isDir};
                if(isDir)stack.Push(path);
                else {
                    if(requirePrivate)NeedPrivate(path,false);
                    // No contents or hashes leave the process.
                    if(hashFiles)e.Hash=FileHash(path);
                    else using(var f=OpenRead(path,true,true)){}
                }
                map.Add(rel,e);
            }
        }
        return map;
    }
    internal static void RequireComplete(string source,SortedDictionary<string,Entry> entries) {
        foreach(string rel in Required) {
            Need(entries.ContainsKey(rel)&&!entries[rel].Directory,"Required identity/configuration file is missing.");
        }
        // Preserve source policy. Never silently re-create or disable the trust store.
        using(var f=OpenRead(Path.Combine(source,"config.ini"),true,true)) {
            Need(f.Length<=1024*1024,"Configuration exceeds safe inspection size.");
            using(var r=new StreamReader(f,Encoding.UTF8,true)) {
                string ini=r.ReadToEnd();
                var matches=Regex.Matches(ini,@"(?im)^[ \t]*trusted_devices_only[ \t]*=[^\r\n]*");
                Need(matches.Count==1&&Regex.IsMatch(matches[0].Value,
                    @"(?i)^[ \t]*trusted_devices_only[ \t]*=[ \t]*(true|yes|1)[ \t]*$"),
                    "Trusted-device-only restrictions are not explicitly enabled.");
            }
        }
    }
    internal static void Verify(string root,SortedDictionary<string,Entry> expected,bool requirePrivate) {
        var actual=Inventory(root,true,requirePrivate);
        Need(actual.Count==expected.Count,"Profile tree changed.");
        foreach(var pair in expected) {
            Entry entry;
            Need(actual.TryGetValue(pair.Key,out entry)&&entry.Directory==pair.Value.Directory,
                "Profile tree changed.");
            if(!entry.Directory)Need(entry.Hash==pair.Value.Hash,"Profile content changed.");
        }
    }
    internal static void GuardStopped() {
        foreach(string name in new[]{"CrossDesk","crossdesk_service","crossdesk_session_helper","crossdesk_privacy_cursor_helper"}) {
            var processes=Process.GetProcessesByName(name);
            try {Need(processes.Length==0,"CrossDesk is running. Nothing was stopped.");}
            finally {foreach(var process in processes)process.Dispose();}
        }
        var services=ServiceController.GetServices();
        try {
            Need(!services.Any(s=>String.Equals(s.ServiceName,"CrossDeskService",StringComparison.OrdinalIgnoreCase)),
                "CrossDeskService exists. No service was changed.");
        } finally {foreach(var s in services)s.Dispose();}
    }
    internal sealed class Outcome {
        internal string Backup;
        internal int Files,Directories;
    }
    internal static Outcome Recover(string root,Action guard,Action<string> log) {
        root=LocalDirectory(root);
        using(var parent=OpenPlain(root,true,true)){}
        string data=LocalDirectory(Path.Combine(root,"data"));
        // The current copied profile is the ONLY source. Do not copy from another
        // package, repair source ACLs in place, or generate any new identity.
        var entries=Inventory(data,true,false);
        RequireComplete(data,entries);
        Verify(data,entries,false);
        int count=entries.Values.Count(e=>!e.Directory);
        log("PREFLIGHT: complete current-user-owned regular profile; "+count+" file hashes checked locally.");
        var slots=ChooseSlots(root,delegate{return Guid.NewGuid().ToString("N").Substring(0,3);});
        string stage=slots.Stage,backup=slots.Backup,failed=slots.Failed;
        Need(stage.Length==data.Length&&backup.Length==data.Length&&failed.Length==data.Length,
            "Staging would increase profile path length.");
        NewPrivateDirectory(stage);
        log("STAGING: "+Path.GetFileName(stage)+" (same path length as data), private new copy; original untouched.");
        foreach(var e in entries.Values.Where(x=>x.Directory).OrderBy(x=>x.Rel.Length))
            NewPrivateDirectory(Path.Combine(stage,e.Rel));
        foreach(var e in entries.Values.Where(x=>!x.Directory)) {
            string target=Path.Combine(stage,e.Rel);
            using(var read=OpenRead(Path.Combine(data,e.Rel),true,true)) {
                using(var write=NewPrivateFile(target)) {read.CopyTo(write);write.Flush(true);}
                read.Position=0;
                Need(Hash(read)==e.Hash,"Source changed after preflight.");
            }
            NeedPrivate(target,false);
            Need(FileHash(target)==e.Hash,"Staging bytes differ from source.");
        }
        Verify(stage,entries,true);
        Verify(data,entries,false);
        guard();
        Verify(data,entries,false);
        guard();
        Need(PathAvailable(backup)&&PathAvailable(failed),"Backup or failed-copy path already exists.");
        log("VERIFIED: "+count+" file hashes match; all destination ACLs private.");
        log("BACKUP: "+Path.GetFileName(backup));
        Directory.Move(data,backup);
        bool installed=false;
        try {
            Directory.Move(stage,data);installed=true;
            Verify(data,entries,true);
        } catch {
            // Preserve both copies even if the transaction/rollback is interrupted.
            if(installed&&Directory.Exists(data))Directory.Move(data,failed);
            if(PathAvailable(data))Directory.Move(backup,data);
            throw;
        }
        log("SUCCESS: protected copy activated; original data and its ACLs retained.");
        return new Outcome{Backup=backup,Files=count,Directories=entries.Count-count};
    }
}

internal static class RepairProgram {
    static void Usage() {
        Console.WriteLine("NetherDesk local portable data recovery v2 (unsigned developer utility)");
        Console.WriteLine("Double-click: confirms the integrated folder in Downloads.");
        Console.WriteLine("Or: Migrate-NetherDeskData-v2.exe --portable-root <absolute folder> --apply");
        Console.WriteLine("No administrator permissions, services, network, or script engine.");
    }
    public static int Main(string[] args) {
        bool interactive=args.Length==0;
        int code=1;
        try {
            if(args.Length==1&&args[0]=="--help"){Usage();return 0;}
            Usage();
            ProfileMigration.NeedOrdinaryUser();
            string root;
            if(interactive) {
                root=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile),
                    "Downloads","NetherDesk-win-x64-integrated-dev");
                Console.WriteLine("Target: "+root);
                Console.WriteLine("The original data directory will be kept as a backup.");
                Console.WriteLine("Only continue with local or reliable backup access, and CrossDesk closed.");
                Console.Write("Continue with protected copy? Type Y then Enter: ");
                string input=Console.ReadLine();
                if(!String.Equals(input,"Y",StringComparison.OrdinalIgnoreCase)) {
                    Console.WriteLine("Cancelled. No data changed.");return 0;
                }
            } else {
                ProfileMigration.Need(args.Length==3&&args[0]=="--portable-root"&&args[2]=="--apply",
                    "Specify the exact folder and explicit --apply, or double-click.");
                root=args[1];
            }
            root=ProfileMigration.LocalDirectory(root);
            ProfileMigration.VerifyPackage(root);
            ProfileMigration.GuardStopped();
            ProfileMigration.Recover(root,ProfileMigration.GuardStopped,Console.WriteLine);
            Console.WriteLine("No CrossDesk process, service, driver, or network was started or modified.");
            Console.WriteLine("Keep the backup. Prior broad ACLs cannot prove there were no earlier changes.");
            Console.WriteLine("Inspect the expected trusted-device list locally before remote access.");
            code=0;
        } catch(Refusal e) {
            Console.WriteLine("REFUSED: "+e.Message+" Original data or backup has not been deleted.");
        } catch(Exception e) {
            Console.WriteLine("STOP: "+e.GetType().Name+" HRESULT=0x"+e.HResult.ToString("X8",CultureInfo.InvariantCulture)+
                ". Keep the original and any named backup/staging directories. No data was deleted.");
        }
        if(interactive){Console.WriteLine("Press Enter to close.");Console.ReadLine();}
        return code;
    }
}
