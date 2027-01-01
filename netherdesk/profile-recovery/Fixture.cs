// Benign Windows test of the production managed migration functions.
// Compiled separately; no fixture mode or synthetic privileges in deliverable.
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

internal static class ProfileToolFixture {
    static string baseDir;
    static void Need(bool ok,string text){if(!ok)throw new Exception(text);}
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool CreateHardLinkW(string newFile,string existing,IntPtr reserved);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern SafeFileHandle CreateFileW(string path,uint access,uint share,IntPtr sd,uint creation,uint flags,IntPtr template);

    static string MakePortable(string name) {
        string root=Path.Combine(baseDir,name);
        ProfileMigration.NewPrivateDirectory(root);
        string data=Path.Combine(root,"data");
        ProfileMigration.NewPrivateDirectory(data);
        ProfileMigration.NewPrivateDirectory(Path.Combine(data,"trusted-devices"));
        ProfileMigration.NewPrivateDirectory(Path.Combine(data,"nested test"));
        foreach(string rel in ProfileMigration.Required.Concat(new[]{
            @"trusted-devices\identity.json.lock",@"nested test\preserved.bin"})) {
            string content=rel=="config.ini"?"[Settings]\r\ntrusted_devices_only=true\r\n":"synthetic-only-"+name+"-"+rel;
            var bytes=Encoding.UTF8.GetBytes(content);
            using(var file=ProfileMigration.NewPrivateFile(Path.Combine(data,rel))){
                file.Write(bytes,0,bytes.Length);file.Flush(true);
            }
        }
        return root;
    }
    static string Data(string root){return Path.Combine(root,"data");}
    static string Sddl(string path,bool directory) {
        FileSystemSecurity sec=directory?(FileSystemSecurity)Directory.GetAccessControl(path,AccessControlSections.Owner|AccessControlSections.Access):
            File.GetAccessControl(path,AccessControlSections.Owner|AccessControlSections.Access);
        return sec.GetSecurityDescriptorSddlForm(AccessControlSections.Owner|AccessControlSections.Access);
    }
    static void Probe(string path,bool directory,bool accept) {
        string exe=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"acl-probe.exe");
        var si=new ProcessStartInfo(exe,"\""+path+"\" "+(directory?"directory":"file")+" "+(accept?"accept":"refuse"));
        si.UseShellExecute=false;
        using(var p=Process.Start(si)){p.WaitForExit();Need(p.ExitCode==0,"Native Windows ACL predicate disagreed.");}
    }
    static void Reject(string root,Action act,bool preflight) {
        string data=Data(root),check=Path.Combine(data,"secure_cache_v3.enc");
        string hash=ProfileMigration.FileHash(check);
        int old=Directory.GetDirectories(root,"data.before-migration-*").Length;
        int stages=Directory.GetDirectories(root,"data.protected-stage-*").Length;
        bool refused=false;
        try{act();}catch(Refusal){refused=true;}
        Need(refused,"Expected a fail-closed refusal.");
        Need(ProfileMigration.FileHash(check)==hash,"Original changed on refusal.");
        Need(Directory.GetDirectories(root,"data.before-migration-*").Length==old,"Refusal renamed original.");
        if(preflight)Need(Directory.GetDirectories(root,"data.protected-stage-*").Length==stages,"Preflight created a stage.");
    }
    static void NamedStream(string path) {
        using(var h=CreateFileW(path+":synthetic",0x40000000,0,IntPtr.Zero,1,0,IntPtr.Zero)){
            Need(!h.IsInvalid,"Could not create synthetic ADS.");
            using(var s=new FileStream(h,FileAccess.Write)){s.WriteByte(7);s.Flush();}
        }
    }
    public static int Main() {
        ProfileMigration.NeedOrdinaryUser();
        baseDir=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"managed-test");
        ProfileMigration.NewPrivateDirectory(baseDir);
        string root=MakePortable("integrated portable");
        string data=Data(root);
        foreach(string rel in new[]{@"trusted-devices\devices.json","server_identities.json"}) {
            string path=Path.Combine(data,rel);
            // Only synthetic files: reproduce Explorer inheriting some broader ACL.
            var sec=File.GetAccessControl(path,AccessControlSections.Access);
            sec.AddAccessRule(new FileSystemAccessRule(new SecurityIdentifier(WellKnownSidType.WorldSid,null),
                FileSystemRights.Read,AccessControlType.Allow));
            File.SetAccessControl(path,sec);
            Probe(path,false,false);
        }
        var before=ProfileMigration.Inventory(data,true,false);
        var acls=before.ToDictionary(e=>e.Key,e=>Sddl(Path.Combine(data,e.Key),e.Value.Directory),StringComparer.OrdinalIgnoreCase);
        string rootAcl=Sddl(data,true);
        var outcome=ProfileMigration.Recover(root,delegate{},Console.WriteLine);
        Need(outcome.Files==7&&outcome.Directories==2,"Profile shape changed.");
        Need(Directory.Exists(outcome.Backup),"Sole original backup missing.");
        Need(Sddl(outcome.Backup,true)==rootAcl,"Original root ACL modified.");
        ProfileMigration.Verify(Data(root),before,true);
        ProfileMigration.Verify(outcome.Backup,before,false);
        foreach(var e in before) {
            Need(Sddl(Path.Combine(outcome.Backup,e.Key),e.Value.Directory)==acls[e.Key],
                "Original child ACL modified.");
            Probe(Path.Combine(Data(root),e.Key),e.Value.Directory,true);
        }
        Probe(Path.Combine(outcome.Backup,@"trusted-devices\devices.json"),false,false);
        Probe(Path.Combine(outcome.Backup,"server_identities.json"),false,false);
        Console.WriteLine("PASS sole-copy content hashes, original ACLs, native private ACL predicate.");

        string missing=MakePortable("missing");
        File.Delete(Path.Combine(Data(missing),"server_identities.json")); // synthetic test only
        Reject(missing,delegate{ProfileMigration.Recover(missing,delegate{},Console.WriteLine);},true);
        Reject(root,delegate{ProfileMigration.Recover(root,delegate{throw new Refusal("synthetic process appeared");},Console.WriteLine);},false);
        string linked=MakePortable("hardlink");
        Need(CreateHardLinkW(Path.Combine(Data(linked),"hardcopy.bin"),
            Path.Combine(Data(linked),@"nested test\preserved.bin"),IntPtr.Zero),"Synthetic hard link failed.");
        Reject(linked,delegate{ProfileMigration.Recover(linked,delegate{},Console.WriteLine);},true);
        string junction=MakePortable("junction");
        var command=new ProcessStartInfo(Environment.GetEnvironmentVariable("ComSpec"),
            "/d /c mklink /J \""+Path.Combine(Data(junction),"link")+"\" \""+Path.Combine(Data(root),"nested test")+"\"");
        command.UseShellExecute=false;
        using(var p=Process.Start(command)){p.WaitForExit();Need(p.ExitCode==0,"Synthetic junction failed.");}
        Reject(junction,delegate{ProfileMigration.Recover(junction,delegate{},Console.WriteLine);},true);
        string ads=MakePortable("alternate stream file");
        NamedStream(Path.Combine(Data(ads),@"nested test\preserved.bin"));
        Reject(ads,delegate{ProfileMigration.Recover(ads,delegate{},Console.WriteLine);},true);
        string dirAds=MakePortable("alternate stream directory");
        NamedStream(Path.Combine(Data(dirAds),"nested test"));
        Reject(dirAds,delegate{ProfileMigration.Recover(dirAds,delegate{},Console.WriteLine);},true);
        string foreign=MakePortable("foreign owner");
        string moved=Path.Combine(Data(foreign),"foreign-owner.bin");
        File.Move(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"foreign-owner.bin"),moved);
        Need(!File.GetAccessControl(moved,AccessControlSections.Owner).GetOwner(typeof(SecurityIdentifier)).Equals(ProfileMigration.User),
            "Synthetic foreign owner must be different.");
        Reject(foreign,delegate{ProfileMigration.Recover(foreign,delegate{},Console.WriteLine);},true);
        // Verify actual released EXE entry refuses an unrelated path without
        // mutating it. Test uses no CrossDesk binary and no actual profile.
        string exe=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"Migrate-NetherDeskData.exe");
        var si=new ProcessStartInfo(exe,"--portable-root \""+root+"\" --apply");
        si.UseShellExecute=false;
        string check=ProfileMigration.FileHash(Path.Combine(Data(root),"secure_cache_v3.enc"));
        using(var p=Process.Start(si)){p.WaitForExit();Need(p.ExitCode==1,"Unrelated package was not refused.");}
        Need(ProfileMigration.FileHash(Path.Combine(Data(root),"secure_cache_v3.enc"))==check,"Invalid entry changed data.");
        Console.WriteLine("PASS ordinary-user managed/NTFS test: missing, guard, hardlink, junction, file/dir ADS, foreign owner, wrong package refusals.");
        return 0;
    }
}
