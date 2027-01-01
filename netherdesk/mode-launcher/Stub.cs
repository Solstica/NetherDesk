// Synthetic child used only in CI. No network, no remote control.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading;
internal static class Stub {
    static readonly string[] keys={
        "NETHERDESK_OFFICE_RELAY_KBPS","NETHERDESK_OFFICE_RELAY_QUEUE",
        "NETHERDESK_OFFICE_TRACE","NETHERDESK_OFFICE_ENDPOINT","NETHERDESK_WAN_QUEUE",
        "NETHERDESK_LOW_BW_OFFICE","NETHERDESK_PRIVATE_TURN_URL",
        "NETHERDESK_PRIVATE_TURN_EXPIRY_UTC"
    };
    public static int Main(string[] args){
        if(args.Length==1&&args[0]=="--hold"){Thread.Sleep(5000);return 0;}
        string folder=AppDomain.CurrentDomain.BaseDirectory;
        bool cwd=String.Equals(folder.TrimEnd('\\'),Environment.CurrentDirectory.TrimEnd('\\'),StringComparison.OrdinalIgnoreCase);
        var observed=new Dictionary<string,string>();
        foreach(string key in keys){
            string value=Environment.GetEnvironmentVariable(key);
            if(value!=null)observed[key]=value;
        }
        string env=String.Join(";",observed.OrderBy(x=>x.Key,StringComparer.Ordinal).Select(x=>x.Key+"="+x.Value));
        File.WriteAllLines(Path.Combine(folder,"profile-fixture-result.txt"),new[]{cwd?"CWD_OK":"CWD_BAD",env,Environment.GetEnvironmentVariable("NETHERDESK_FIXTURE_UNRELATED")??""});
        return 0;
    }
}
