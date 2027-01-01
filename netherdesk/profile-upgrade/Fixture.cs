// Benign isolated Windows fixture of the actual side-by-side migration function.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Text;
using Microsoft.Win32.SafeHandles;
internal static class UpgradeFixture {
    static string baseDir;
    static void Need(bool ok,string reason){if(!ok)throw new Exception(reason);}
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool CreateHardLinkW(string name,string source,IntPtr reserved);
    static string Root(string name) {
        string root=Path.Combine(baseDir,name);
        ProfileMigration.NewPrivateDirectory(root);
        return root;
    }
    static void Write(string path,string text) {
        using(var file=ProfileMigration.NewPrivateFile(path)){
            byte[] bytes=Encoding.UTF8.GetBytes(text);file.Write(bytes,0,bytes.Length);file.Flush(true);
        }
    }
    static string Source(string name) {
        string root=Root(name);
        string data=Path.Combine(root,"data");
        ProfileMigration.NewPrivateDirectory(data);
        ProfileMigration.NewPrivateDirectory(Path.Combine(data,"trusted-devices"));
        ProfileMigration.NewPrivateDirectory(Path.Combine(data,"nested"));
        foreach(string rel in ProfileMigration.Required.Concat(new[]{@"nested\preserved.bin"}))
            Write(Path.Combine(data,rel),rel=="config.ini"?"[Settings]\r\ntrusted_devices_only=true\r\n":"synthetic-"+rel);
        // New application-generated files may inherit the private parent ACL.
        File.WriteAllText(Path.Combine(data,"nested","inherited.txt"),"synthetic inherited file");
        ProfileMigration.NeedPrivate(Path.Combine(data,"nested","inherited.txt"),false,false);
        Write(Path.Combine(root,"CrossDesk.exe"),"unrelated benign executable fixture bytes");
        return root;
    }
    static string Data(string root){return Path.Combine(root,"data");}
    static string Sddl(string path,bool dir) {
        FileSystemSecurity sec=dir?(FileSystemSecurity)Directory.GetAccessControl(path,AccessControlSections.Owner|AccessControlSections.Access):
            File.GetAccessControl(path,AccessControlSections.Owner|AccessControlSections.Access);
        return sec.GetSecurityDescriptorSddlForm(AccessControlSections.Owner|AccessControlSections.Access);
    }
    static void Probe(string path,bool directory) {
        string exe=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"acl-probe.exe");
        var si=new ProcessStartInfo(exe,"\""+path+"\" "+(directory?"directory":"file")+" accept");
        si.UseShellExecute=false;
        using(var p=Process.Start(si)){p.WaitForExit();Need(p.ExitCode==0,"Native private ACL check failed.");}
    }
    static void Reject(Action act,string reason) {
        bool refused=false;
        try{act();}catch(Refusal e){refused=true;Need(e.Message.Contains(reason),"Wrong refusal reason: "+e.Message);}
        Need(refused,"Expected refusal.");
    }
    static void Clone(string source,string target,Action guard) {
        ProfileMigration.CloneForUpgrade(source,target,guard,Console.WriteLine);
    }
    public static int Main() {
        ProfileMigration.NeedOrdinaryUser();
        baseDir=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"upgrade-test");
        ProfileMigration.NewPrivateDirectory(baseDir);
        string source=Source("old-ordinary"),target=Root("new-ordinary");
        string data=Data(source);
        var entries=ProfileMigration.Inventory(data,true,true,false);
        var acls=entries.ToDictionary(e=>e.Key,e=>Sddl(Path.Combine(data,e.Key),e.Value.Directory),StringComparer.OrdinalIgnoreCase);
        string sourceAcl=Sddl(data,true),exeHash=ProfileMigration.FileHash(Path.Combine(source,"CrossDesk.exe"));
        ProfileMigration.VerifyPinnedPackage(source,exeHash);
        Reject(delegate{ProfileMigration.VerifyPinnedPackage(source,new string('0',64));},"does not match");
        Clone(source,target,delegate{});
        ProfileMigration.Verify(data,entries,true,false);
        ProfileMigration.Verify(Data(target),entries,true);
        Need(Sddl(data,true)==sourceAcl,"Source root ACL changed.");
        Need(ProfileMigration.FileHash(Path.Combine(source,"CrossDesk.exe"))==exeHash,"Source EXE changed.");
        foreach(var e in entries){
            Need(Sddl(Path.Combine(data,e.Key),e.Value.Directory)==acls[e.Key],"Source child ACL changed.");
            Probe(Path.Combine(Data(target),e.Key),e.Value.Directory);
        }
        Probe(Data(target),true);
        Console.WriteLine("PASS read-only source byte/ACL/EXE preservation; independent current-user protected destination; native ACL checks.");
        // Re-running against initialized data must fail *before* a stage is created.
        int dirs=Directory.GetDirectories(target).Length;
        Reject(delegate{Clone(source,target,delegate{});},"already exists");
        Need(Directory.GetDirectories(target).Length==dirs,"Existing destination created a stage.");
        ProfileMigration.Verify(Data(target),entries,true);
        Reject(delegate{Clone(source,source,delegate{});},"separate");
        string nested=Path.Combine(source,"nested-target");ProfileMigration.NewPrivateDirectory(nested);
        Reject(delegate{Clone(source,nested,delegate{});},"separate");
        string guardTarget=Root("new-guard");int checks=0;
        Reject(delegate{Clone(source,guardTarget,delegate{if(++checks==2)throw new Refusal("synthetic process started");});},"synthetic process");
        Need(!Directory.Exists(Data(guardTarget)),"Guard failure activated new data.");
        ProfileMigration.Verify(data,entries,true,false);
        string appearTarget=Root("new-appeared");checks=0;
        Reject(delegate{Clone(source,appearTarget,delegate{if(++checks==2){
            ProfileMigration.NewPrivateDirectory(Data(appearTarget));
            Write(Path.Combine(Data(appearTarget),"sentinel"),"must survive");}});},"Destination data appeared");
        Need(File.ReadAllText(Path.Combine(Data(appearTarget),"sentinel"))=="must survive","Racing destination overwritten.");
        string broad=Source("old-broad"),broadTarget=Root("new-broad");
        string broadFile=Path.Combine(Data(broad),"server_identities.json");
        var sec=File.GetAccessControl(broadFile,AccessControlSections.Access);
        sec.AddAccessRule(new FileSystemAccessRule(new SecurityIdentifier(WellKnownSidType.WorldSid,null),FileSystemRights.Read,AccessControlType.Allow));
        File.SetAccessControl(broadFile,sec);
        Reject(delegate{Clone(broad,broadTarget,delegate{});},"not current-user-only");
        Need(!Directory.Exists(Data(broadTarget)),"Broad ACL destination created.");
        string linked=Source("old-link"),linkTarget=Root("new-link");
        Need(CreateHardLinkW(Path.Combine(Data(linked),"link.bin"),Path.Combine(Data(linked),@"nested\preserved.bin"),IntPtr.Zero),"Synthetic hardlink creation failed.");
        Reject(delegate{Clone(linked,linkTarget,delegate{});},"multiple hard links");
        string missing=Source("old-missing"),missingTarget=Root("new-missing");
        File.Delete(Path.Combine(Data(missing),"server_identities.json")); // synthetic fixture only
        Reject(delegate{Clone(missing,missingTarget,delegate{});},"Required identity");
        // Exact legacy 255-character path with equal-length destination root.
        string longSource=Source("old-bound"),longTarget=Root("new-bound");
        string longData=Data(longSource);
        string first=Path.Combine(longData,new string('a',70));
        ProfileMigration.NewPrivateDirectory(first);
        string second=Path.Combine(first,new string('b',230-first.Length-1));
        ProfileMigration.NewPrivateDirectory(second);
        string leaf=Path.Combine(second,new string('c',20)+".bin");
        Need(leaf.Length==255,"Incorrect legacy boundary.");
        Write(leaf,"synthetic long path");
        var longBefore=ProfileMigration.Inventory(longData,true,true,false);
        Clone(longSource,longTarget,delegate{});
        ProfileMigration.Verify(longData,longBefore,true,false);
        ProfileMigration.Verify(Data(longTarget),longBefore,true);
        // The actual user-facing exe must refuse unrelated executable hashes.
        string wrongTarget=Root("new-wrong");
        Write(Path.Combine(wrongTarget,"CrossDesk.exe"),"not the pinned new executable");
        string upgradeExe=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Copy-NetherDeskProfile.exe");
        var si=new ProcessStartInfo(upgradeExe,"--source \""+source+"\" --destination \""+wrongTarget+"\" --apply");
        si.UseShellExecute=false;
        using(var p=Process.Start(si)){p.WaitForExit();Need(p.ExitCode==1,"Wrong package was not refused.");}
        Need(!Directory.Exists(Data(wrongTarget)),"Wrong package entry wrote destination data.");
        Console.WriteLine("PASS existing/racing data, overlap, running guard, broad ACL, hardlink, required file, actual wrong-pin entry; real 255-char path.");
        return 0;
    }
}
