Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public class StudioTest {
 public delegate bool EnumProc(IntPtr h, IntPtr l);
 [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p,IntPtr l);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h,StringBuilder s,int n);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 public static string List(int pid) { string s=""; EnumWindows((h,l)=>{uint p;GetWindowThreadProcessId(h,out p);if(p==pid&&IsWindowVisible(h)){var t=new StringBuilder(256);GetWindowText(h,t,256);s+=h.ToInt64()+"|"+t+"\n";}return true;},IntPtr.Zero);return s; }
}
'@
$p=Get-Process | Where-Object {$_.ProcessName -like 'DeSmuME-*'} | Select-Object -First 1
[StudioTest]::List($p.Id)
