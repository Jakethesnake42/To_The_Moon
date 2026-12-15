# Captures every PIE window of the running editor (titles containing "NetMode") to PNG, without input or focus changes.
# Usage: capture_pie_windows.ps1 -OutDir <folder> -Prefix <name>
param([Parameter(Mandatory)][string]$OutDir, [Parameter(Mandatory)][string]$Prefix)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class PieWin {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  public static List<KeyValuePair<IntPtr,string>> Find(uint pid, string needle) {
    var res = new List<KeyValuePair<IntPtr,string>>();
    EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p);
      if (p == pid && IsWindowVisible(h)) { var sb = new StringBuilder(512); GetWindowText(h, sb, 512);
        if (sb.ToString().Contains(needle)) res.Add(new KeyValuePair<IntPtr,string>(h, sb.ToString())); }
      return true; }, IntPtr.Zero);
    return res;
  }
}
"@
[void][PieWin]::SetProcessDPIAware()
New-Item -ItemType Directory -Force $OutDir | Out-Null
$ed = Get-Process UnrealEditor | Select-Object -First 1
foreach ($w in [PieWin]::Find([uint32]$ed.Id, "NetMode")) {
  $r = New-Object PieWin+RECT; [void][PieWin]::GetWindowRect($w.Key, [ref]$r)
  $bmp = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
  $g = [System.Drawing.Graphics]::FromImage($bmp); $hdc = $g.GetHdc()
  [void][PieWin]::PrintWindow($w.Key, $hdc, 2); $g.ReleaseHdc($hdc); $g.Dispose()
  $tag = if ($w.Value -match "Client (\d+)") { "client$($Matches[1])" } elseif ($w.Value -match "Server") { "server" } else { "win" }
  $path = Join-Path $OutDir "$Prefix`_$tag.png"; $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
  "$path  <- '$($w.Value)'"
}
