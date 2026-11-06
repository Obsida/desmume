param([string]$Output = "$PSScriptRoot\native-window.png", [int]$Command = 0)
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class StudioCapture {
 [StructLayout(LayoutKind.Sequential)] public struct RECT {public int Left,Top,Right,Bottom;}
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out RECT r);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint flags);
 [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
}
'@
Add-Type -AssemblyName System.Drawing
$p=Get-Process | Where-Object {$_.ProcessName -like 'DeSmuME-*'} | Select-Object -First 1
if(-not $p){throw 'DeSmuME is not running'}
$h=$p.MainWindowHandle
[StudioCapture]::SetForegroundWindow($h) | Out-Null
if($Command){[StudioCapture]::SendMessage($h,0x111,[IntPtr]$Command,[IntPtr]::Zero) | Out-Null; $h=[StudioCapture]::GetForegroundWindow()}
$r=New-Object StudioCapture+RECT
[StudioCapture]::GetWindowRect($h,[ref]$r) | Out-Null
$b=New-Object System.Drawing.Bitmap(($r.Right-$r.Left),($r.Bottom-$r.Top))
$g=[System.Drawing.Graphics]::FromImage($b)
$dc=$g.GetHdc()
try{[StudioCapture]::PrintWindow($h,$dc,2) | Out-Null}finally{$g.ReleaseHdc($dc)}
$b.Save($Output,[System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose();$b.Dispose()
Write-Output $Output
