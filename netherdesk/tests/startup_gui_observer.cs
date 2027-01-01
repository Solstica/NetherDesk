// Benign startup observer for a disposable Windows CI VM.
// Nothing is elevated: only a freshly created standard user may run the
// original executable, with no inherited CI token and no command-line flags.
// The caller independently establishes effective deny-in/deny-out firewall
// rules before calling this helper. No remote input, capture, or credentials.
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Text;
using System.Threading;

public static class StartupGuiObserver {
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
  struct STARTUPINFO {
    public int cb; public string lpReserved,lpDesktop,lpTitle;
    public int dwX,dwY,dwXSize,dwYSize,dwXCountChars,dwYCountChars,dwFillAttribute,dwFlags;
    public short wShowWindow,cbReserved2; public IntPtr lpReserved2,hStdInput,hStdOutput,hStdError;
  }
  [StructLayout(LayoutKind.Sequential)]
  struct PROCESS_INFORMATION {
    public IntPtr hProcess,hThread; public uint dwProcessId,dwThreadId;
  }
  [StructLayout(LayoutKind.Sequential)]
  struct BASIC_LIMIT {
    public long PerProcessUserTimeLimit,PerJobUserTimeLimit;
    public uint LimitFlags;
    public UIntPtr MinimumWorkingSetSize,MaximumWorkingSetSize;
    public uint ActiveProcessLimit;
    public UIntPtr Affinity;
    public uint PriorityClass,SchedulingClass;
  }
  [StructLayout(LayoutKind.Sequential)]
  struct IO_COUNTERS {
    public ulong ReadOperationCount,WriteOperationCount,OtherOperationCount,ReadTransferCount,WriteTransferCount,OtherTransferCount;
  }
  [StructLayout(LayoutKind.Sequential)]
  struct EXTENDED_LIMIT {
    public BASIC_LIMIT BasicLimitInformation;
    public IO_COUNTERS IoInfo;
    public UIntPtr ProcessMemoryLimit,JobMemoryLimit,PeakProcessMemoryUsed,PeakJobMemoryUsed;
  }
  [StructLayout(LayoutKind.Sequential)]
  struct RECT { public int Left,Top,Right,Bottom; }

  [DllImport("advapi32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
  static extern bool CreateProcessWithLogonW(string user,string domain,string password,uint logonFlags,
    string application,StringBuilder command,uint creationFlags,IntPtr environment,string cwd,
    ref STARTUPINFO startup,out PROCESS_INFORMATION process);
  [DllImport("kernel32.dll",SetLastError=true)] static extern IntPtr CreateJobObjectW(IntPtr attributes,IntPtr name);
  [DllImport("kernel32.dll",SetLastError=true)] static extern bool SetInformationJobObject(IntPtr h,int kind,ref EXTENDED_LIMIT info,uint size);
  [DllImport("kernel32.dll",SetLastError=true)] static extern bool AssignProcessToJobObject(IntPtr job,IntPtr process);
  [DllImport("kernel32.dll",SetLastError=true)] static extern uint ResumeThread(IntPtr thread);
  [DllImport("kernel32.dll",SetLastError=true)] static extern bool TerminateProcess(IntPtr process,uint code);
  [DllImport("kernel32.dll",SetLastError=true)] static extern bool CloseHandle(IntPtr h);
  [DllImport("kernel32.dll",SetLastError=true)] static extern uint WaitForSingleObject(IntPtr h,uint ms);
  [DllImport("kernel32.dll",SetLastError=true)] static extern bool GetExitCodeProcess(IntPtr h,out uint code);
  [DllImport("kernel32.dll",SetLastError=true)] static extern bool ProcessIdToSessionId(uint pid,out uint session);
  [DllImport("advapi32.dll",SetLastError=true)] static extern bool OpenProcessToken(IntPtr process,uint access,out IntPtr token);
  [DllImport("advapi32.dll",SetLastError=true)] static extern bool GetTokenInformation(IntPtr token,int kind,IntPtr info,uint size,out uint needed);
  [DllImport("advapi32.dll",SetLastError=true)] static extern IntPtr GetSidSubAuthorityCount(IntPtr sid);
  [DllImport("advapi32.dll",SetLastError=true)] static extern IntPtr GetSidSubAuthority(IntPtr sid,uint index);
  delegate bool EnumProc(IntPtr window,IntPtr param);
  [DllImport("user32.dll",SetLastError=true)] static extern bool EnumWindows(EnumProc callback,IntPtr param);
  [DllImport("user32.dll",SetLastError=true)] static extern uint GetWindowThreadProcessId(IntPtr win,out uint pid);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr win);
  [DllImport("user32.dll")] static extern bool IsIconic(IntPtr win);
  [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr win,uint command);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassNameW(IntPtr win,StringBuilder name,int max);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowTextLengthW(IntPtr win);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr win,out RECT rect);
  [DllImport("user32.dll")] static extern uint WaitForInputIdle(IntPtr process,uint ms);

  public sealed class Result {
    public string State="not_tested";
    public int Win32Error=0;
    public uint ExitCode=0;
    public bool Started=false,NormalToken=false,SameInteractiveSession=false,VisibleMain=false,InputIdle=false,VisibleDialog=false;
  }
  static string ValidateToken(IntPtr process,string expectedSid) {
    IntPtr token;
    if (!OpenProcessToken(process,0x0008,out token)) return "open_child_token_failed";
    try {
      using (var id=new WindowsIdentity(token)) {
        if (id.User==null || id.User.Value!=expectedSid) return "wrong_child_user";
        if (new WindowsPrincipal(id).IsInRole(WindowsBuiltInRole.Administrator)) return "administrator_child_refused";
      }
      uint needed; IntPtr value=Marshal.AllocHGlobal(4);
      try {
        if (!GetTokenInformation(token,20,value,4,out needed) || Marshal.ReadInt32(value)!=0) return "elevated_or_unknown_child_refused";
      } finally {Marshal.FreeHGlobal(value);}
      GetTokenInformation(token,25,IntPtr.Zero,0,out needed);
      if (needed==0 || needed>65536) return "unknown_child_integrity";
      IntPtr label=Marshal.AllocHGlobal((int)needed);
      try {
        if (!GetTokenInformation(token,25,label,needed,out needed)) return "unknown_child_integrity";
        IntPtr sid=Marshal.ReadIntPtr(label);
        byte count=Marshal.ReadByte(GetSidSubAuthorityCount(sid));
        if (count==0) return "unknown_child_integrity";
        uint rid=unchecked((uint)Marshal.ReadInt32(GetSidSubAuthority(sid,(uint)count-1)));
        // A medium integrity ordinary desktop user; do not substitute high,
        // SYSTEM, or a restricted low-integrity app for this test.
        if (rid<0x2000 || rid>=0x3000) return "nonordinary_child_integrity";
      } finally {Marshal.FreeHGlobal(label);}
      return null;
    } finally {CloseHandle(token);}
  }
  static void InspectWindows(uint pid,Result result) {
    bool main=false,dialog=false;
    bool ok=EnumWindows(delegate(IntPtr hwnd,IntPtr _){
      uint owner; GetWindowThreadProcessId(hwnd,out owner);
      if (owner!=pid || !IsWindowVisible(hwnd) || IsIconic(hwnd)) return true;
      var cls=new StringBuilder(256);GetClassNameW(hwnd,cls,cls.Capacity);
      if (cls.ToString()=="#32770") {dialog=true;return true;}
      RECT r;
      if (GetWindow(hwnd,4)==IntPtr.Zero && GetWindowTextLengthW(hwnd)>0 &&
          GetWindowRect(hwnd,out r) && r.Right-r.Left>=200 && r.Bottom-r.Top>=120) main=true;
      return true;
    },IntPtr.Zero);
    result.VisibleMain=ok&&main;
    result.VisibleDialog=dialog;
  }
  public static Result Observe(string user,string password,string sid,string exe,string cwd) {
    var result=new Result(); uint ownSession;
    if (!ProcessIdToSessionId((uint)Process.GetCurrentProcess().Id,out ownSession) || ownSession==0) {
      result.State="runner_not_interactive";return result;
    }
    IntPtr job=CreateJobObjectW(IntPtr.Zero,IntPtr.Zero);
    if (job==IntPtr.Zero) {result.State="job_create_failed";result.Win32Error=Marshal.GetLastWin32Error();return result;}
    PROCESS_INFORMATION pi=new PROCESS_INFORMATION();
    bool created=false,assigned=false;
    try {
      var limit=new EXTENDED_LIMIT();
      limit.BasicLimitInformation.LimitFlags=0x00002000; // kill only this disposable job tree on close
      if (!SetInformationJobObject(job,9,ref limit,(uint)Marshal.SizeOf(typeof(EXTENDED_LIMIT)))) {
        result.State="job_limit_failed"; result.Win32Error=Marshal.GetLastWin32Error();return result;
      }
      var si=new STARTUPINFO();si.cb=Marshal.SizeOf(typeof(STARTUPINFO));
      // Inherit current station/desktop without altering any desktop/security ACL.
      // Null environment uses the disposable user's own profile, not runner secrets.
      var cmd=new StringBuilder("\""+exe+"\"");
      const uint LOGON_WITH_PROFILE=1, CREATE_SUSPENDED=4, CREATE_UNICODE_ENVIRONMENT=0x400;
      if (!CreateProcessWithLogonW(user,".",password,LOGON_WITH_PROFILE,exe,cmd,
          CREATE_SUSPENDED|CREATE_UNICODE_ENVIRONMENT,IntPtr.Zero,cwd,ref si,out pi)) {
        result.State="ordinary_user_create_failed";result.Win32Error=Marshal.GetLastWin32Error();return result;
      }
      created=true;
      string denied=ValidateToken(pi.hProcess,sid);
      if (denied!=null) {result.State=denied;return result;}
      result.NormalToken=true;
      uint childSession;
      if (!ProcessIdToSessionId(pi.dwProcessId,out childSession)||childSession!=ownSession) {
        result.State="noninteractive_or_different_session";return result;
      }
      result.SameInteractiveSession=true;
      if (!AssignProcessToJobObject(job,pi.hProcess)) {
        result.State="job_assignment_failed";result.Win32Error=Marshal.GetLastWin32Error();return result;
      }
      assigned=true;
      if (ResumeThread(pi.hThread)==0xffffffff) {
        result.State="resume_failed";result.Win32Error=Marshal.GetLastWin32Error();return result;
      }
      result.Started=true;
      var watch=Stopwatch.StartNew();int consecutive=0;
      while (watch.ElapsedMilliseconds<35000) {
        if (WaitForSingleObject(pi.hProcess,0)==0) {
          result.State="early_exit";
          GetExitCodeProcess(pi.hProcess,out result.ExitCode);return result;
        }
        InspectWindows(pi.dwProcessId,result);
        if (result.VisibleDialog) {result.State="startup_dialog";return result;}
        if (result.VisibleMain) {
          result.InputIdle=WaitForInputIdle(pi.hProcess,250)==0;
          consecutive++;
          if (consecutive>=6 && result.InputIdle) {result.State="visible_window_idle";return result;}
        } else consecutive=0;
        Thread.Sleep(350);
      }
      result.State="no_verified_window_within_35s";
      return result;
    } finally {
      // If assignment failed, the child remained suspended; terminate only that
      // exact child. Otherwise closing our job kills only its own process tree.
      if (created&&!assigned) {TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,3000);}
      CloseHandle(job);
      if (created) {
        WaitForSingleObject(pi.hProcess,5000);
        CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
      }
    }
  }
}
