# Burst-captures one PIE window (title containing -Match, e.g. "Client 1" or "Server") N times, Interval ms apart, without
# input or focus changes. Files: <OutDir>/<Prefix>_NN.png; prints "NN <unix ms>" per frame so the shots can be timed.
# Usage: burst_capture.ps1 -OutDir <folder> -Prefix <name> -Match "Client 1" -Count 12 -IntervalMs 500
param([Parameter(Mandatory)][string]$OutDir, [Parameter(Mandatory)][string]$Prefix, [string]$Match = "Client 1",
      [int]$Count = 10, [int]$IntervalMs = 500)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class PieWinB {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  public static IntPtr Find(uint pid, string a, string b) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p);
      if (p == pid && IsWindowVisible(h)) { var sb = new StringBuilder(512); GetWindowText(h, sb, 512);
        var s = sb.ToString(); if (s.Contains(a) && s.Contains(b)) { found = h; return false; } }
      return true; }, IntPtr.Zero);
    return found;
  }
}
"@
[void][PieWinB]::SetProcessDPIAware()
New-Item -ItemType Directory -Force $OutDir | Out-Null
$ed = Get-Process UnrealEditor | Select-Object -First 1
$h = [PieWinB]::Find([uint32]$ed.Id, "NetMode", $Match)
if ($h -eq [IntPtr]::Zero) { "no window matching $Match"; exit 1 }
$t0 = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
for ($i = 0; $i -lt $Count; $i++) {
  $due = $t0 + $i * $IntervalMs
  while ([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds() -lt $due) { Start-Sleep -Milliseconds 5 }
  $r = New-Object PieWinB+RECT; [void][PieWinB]::GetWindowRect($h, [ref]$r)
  $bmp = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
  $g = [System.Drawing.Graphics]::FromImage($bmp); $hdc = $g.GetHdc()
  $ms = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
  [void][PieWinB]::PrintWindow($h, $hdc, 2); $g.ReleaseHdc($hdc); $g.Dispose()
  $bmp.Save((Join-Path $OutDir ("{0}_{1:D2}.png" -f $Prefix, $i)), [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
  "{0:D2} {1}" -f $i, ($ms - $t0)
}
