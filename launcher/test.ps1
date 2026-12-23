# Checks that the launcher and the game window behave like proper Windows applications (docs/app-design.md).
# It uses UI Automation, the interface that screen readers use, so it needs no mouse and cannot click on anybody's work.
#   -Mouse           also drag things with the real pointer. Only when nobody is using the PC.
#   -Shots <folder>  save pictures to look at
param([switch]$Mouse, [string]$Shots)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Drawing; using System.Runtime.InteropServices; using System.Threading;
public static class Win {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct PT { public int X, Y; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
  [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h, int i);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, int m, IntPtr w, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int RegisterWindowMessage(string name);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, int f);
  [DllImport("user32.dll")] static extern IntPtr WindowFromPoint(PT p);
  [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, int m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] static extern void mouse_event(int f, int x, int y, int d, IntPtr e);
  [DllImport("user32.dll")] static extern void keybd_event(byte k, byte s, int f, IntPtr e);
  public static IntPtr Target;   // the only window the real pointer may press on
  static void Mine(int x, int y) {
    if (WindowFromPoint(new PT { X = x, Y = y }) != Target) throw new Exception("another window covers the launcher at " + x + "," + y + ": stopped before clicking on it");
  }
  public static int Hit(IntPtr h, int x, int y) { return (int)SendMessage(h, 0x84, IntPtr.Zero, (IntPtr)((y << 16) | (x & 0xffff))); }
  public static void Front(IntPtr h) { keybd_event(0x12, 0, 0, IntPtr.Zero); SetForegroundWindow(h); keybd_event(0x12, 0, 2, IntPtr.Zero); }
  public static void Picture(IntPtr h, string file) {
    RECT r; GetWindowRect(h, out r);
    using (var b = new Bitmap(r.R - r.L, r.B - r.T)) {
      using (var g = Graphics.FromImage(b)) { var dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); }
      b.Save(file);
    }
  }
  public static void Drag(int x0, int y0, int x1, int y1) {
    Mine(x0, y0); SetCursorPos(x0, y0); Thread.Sleep(60); mouse_event(2, 0, 0, 0, IntPtr.Zero);
    for (int i = 1; i <= 20; i++) { Thread.Sleep(12); SetCursorPos(x0 + (x1 - x0) * i / 20, y0 + (y1 - y0) * i / 20); }
    Thread.Sleep(60); mouse_event(4, 0, 0, 0, IntPtr.Zero); Thread.Sleep(250);
  }
  public static void Wheel(int x, int y, int d) { Mine(x, y); SetCursorPos(x, y); Thread.Sleep(60); mouse_event(0x800, 0, 0, d, IntPtr.Zero); Thread.Sleep(500); }
}
'@
[Win]::SetProcessDpiAwarenessContext([IntPtr](-4)) | Out-Null
$data = Join-Path $env:TEMP "monkey-app-$PID"; $env:MONKEY_DATA = $data   # never the player's own saves
$script:bad = 0
$A = [System.Windows.Automation.AutomationElement]
$T = [System.Windows.Automation.TreeScope]

function Check($what, $ok) { if ($ok) { "  ok    $what" } else { $script:bad++; "  FAIL  $what" } }
function Setting($key) { (@(Get-Content "$data\settings.cfg" -ErrorAction SilentlyContinue) -match "^$key=") -replace "^$key=", '' }
function Shot($name) { if ($Shots) { [Win]::Picture($script:h, "$Shots\$name.png") } }
function Box($el) { $el.Current.BoundingRectangle }
function Attach($process) {   # wait for its window
  for ($i = 0; $i -lt 100; $i++) { Start-Sleep -Milliseconds 150; $process.Refresh(); if ($process.HasExited -or $process.MainWindowHandle -ne 0) { break } }
  Start-Sleep -Milliseconds 700
  $script:p = $process; $script:h = $process.MainWindowHandle; $script:w = $A::FromHandle($script:h)
}
function Open-Launcher { Attach (Start-Process "$root\dist\Uncivilized.exe" -PassThru) }

# The terminal command must reach the game's own starter, whatever folder it is run from, and report whether the program is current. Nothing is started.
$shims = Join-Path $env:TEMP "uncivilized-shims-$PID"; New-Item -ItemType Directory -Force $shims | Out-Null
Set-Content "$shims\monkey.cmd" "@call `"$root\monkey.cmd`" %*" -Encoding ascii   # what an install under the old name left behind
& "$root\install-command.ps1" -Dir $shims
$said = & cmd /c "cd /d %TEMP% && `"$shims\uncivilized.cmd`" -Check" 2>&1 | Out-String
Check "the command `"uncivilized`" reaches the game's starter ($($said.Trim()))" ($said -match 'up to date|needs a rebuild')
Check 'the launcher for the old name "monkey" is removed on install' (-not (Test-Path "$shims\monkey.cmd"))
Remove-Item $shims -Recurse -Force -ErrorAction SilentlyContinue
function Find($name) {   # the control, not the words next to it
  $all = $script:w.FindAll($T::Descendants, (New-Object System.Windows.Automation.PropertyCondition($A::NameProperty, $name)))
  $control = $all | Where-Object { $_.Current.ControlType.ProgrammaticName -ne 'ControlType.Text' } | Select-Object -First 1
  if ($control) { $control } else { $all | Select-Object -First 1 }
}
function Pattern($el, $name) {
  $id = $el.GetSupportedPatterns() | Where-Object { $_.ProgrammaticName -eq "${name}PatternIdentifiers.Pattern" }
  if (-not $id) { throw "$($el.Current.Name) has no $name support" }
  $el.GetCurrentPattern($id)
}
function Check-Edges {   # ask the window what Windows is told each edge does
  $r = New-Object Win+RECT; [Win]::GetWindowRect($h, [ref]$r) | Out-Null
  $cx = [int](($r.L + $r.R) / 2); $cy = [int](($r.T + $r.B) / 2); $left = $r.L + 2; $right = $r.R - 3; $top = $r.T + 2; $bottom = $r.B - 3
  $edges = @('left', 10, $left, $cy), @('right', 11, $right, $cy), @('top', 12, $cx, $top), @('bottom', 15, $cx, $bottom),
    @('top left', 13, $left, $top), @('top right', 14, $right, $top), @('bottom left', 16, $left, $bottom), @('bottom right', 17, $right, $bottom)
  $wrong = $edges | Where-Object { [Win]::Hit($h, $_[2], $_[3]) -ne $_[1] } | ForEach-Object { $_[0] }
  Check "all eight edges and corners resize $wrong" (-not $wrong)
}
function Check-Frame {
  Check 'resizable, with minimise and maximise' ((([Win]::GetWindowLong($h, -16)) -band 0x70000) -eq 0x70000)
  Check-Edges
  $win = Pattern $w Window; $move = Pattern $w Transform
  $win.SetWindowVisualState('Maximized'); Start-Sleep -Milliseconds 700; Check 'maximises' ($win.Current.WindowVisualState -eq 'Maximized')
}

try {
  '== launcher'
  Open-Launcher; Shot 'launcher-normal'
  $min = Box (Find 'Minimise'); $max = Box (Find 'Maximise'); $close = Box (Find 'Close')
  Check 'maximise sits between minimise and close' ($min.Left -lt $max.Left -and $max.Left -lt $close.Left -and $max.Width -gt 20)
  Check 'Windows knows the maximise button (snap layouts)' ([Win]::Hit($h, [int]($max.Left + $max.Width / 2), [int]($max.Top + $max.Height / 2)) -eq 9)
  Check 'the title bar moves the window' ([Win]::Hit($h, [int]((Box $w).Left + 500), [int]((Box $w).Top + 30)) -eq 2)
  Check 'no fullscreen question before starting' (-not (Find 'Fullscreen'))
  Check-Frame; Check 'the button becomes Restore' (Find 'Restore'); Shot 'launcher-max'
  $win = Pattern $w Window; $move = Pattern $w Transform; $win.SetWindowVisualState('Normal'); Start-Sleep -Milliseconds 400

  $move.Resize(200, 200); Start-Sleep -Milliseconds 400; $r = Box $w; Shot 'launcher-small'
  Check "has a sensible smallest size ($([int]$r.Width) x $([int]$r.Height))" ($r.Width -gt 700 -and $r.Height -gt 450)
  $scroll = $w.FindAll($T::Descendants, [System.Windows.Automation.Condition]::TrueCondition) | Where-Object { $_.Current.ClassName -eq 'ScrollViewer' } | Select-Object -First 1
  $sp = Pattern $scroll Scroll; Check 'options scroll when the window is small' $sp.Current.VerticallyScrollable
  $sp.SetScrollPercent(-1, 100); Start-Sleep -Milliseconds 200; Check 'and reach the end' ($sp.Current.VerticalScrollPercent -gt 99); $sp.SetScrollPercent(-1, 0)

  Check 'the field of view is the monkey''s own, not a setting' (-not (Find 'Field of view'))
  (Pattern (Find 'Volume') RangeValue).SetValue(0.35); Check 'a slider is saved at once' ((Setting vol) -eq '0.35')
  $sync = Pattern (Find 'V-sync') Toggle
  $sync.Toggle(); Check 'a switch is saved at once' ((Setting vsync) -eq '0'); $sync.Toggle(); Check 'and turned back' ((Setting vsync) -eq '1')
  (Pattern (Find 'Low') SelectionItem).Select(); Check 'a choice is saved at once' ((Setting quality) -eq 'low')

  # Keyboard focus, and its highlight, must not linger once the player presses somewhere else. The press is made inside the launcher (its test-only message raises the same
  # event as a real press), because Windows ignores a posted mouse message unless the real pointer is over the window, and this test never uses the real pointer.
  $vol = Find 'Volume'; $vol.SetFocus(); Start-Sleep -Milliseconds 300; $had = $vol.Current.HasKeyboardFocus
  $wr = New-Object Win+RECT; [Win]::GetWindowRect($h, [ref]$wr) | Out-Null; $at = [IntPtr]((([int](($wr.B - $wr.T) * 0.14)) -shl 16) -bor [int](($wr.R - $wr.L) * 0.3))
  [Win]::PostMessage($h, [Win]::RegisterWindowMessage('Uncivilized.Test.Press'), [IntPtr]0, $at) | Out-Null
  for ($i = 0; $i -lt 15 -and (Find 'Volume').Current.HasKeyboardFocus; $i++) { Start-Sleep -Milliseconds 200 }   # give a cold start time to answer
  Check 'a control can take keyboard focus' $had; Check 'pressing on empty space lets go of keyboard focus' (-not (Find 'Volume').Current.HasKeyboardFocus)

  if ($Mouse) {
    [Win]::Target = $h; $move.Move(60, 60); [Win]::Front($h); Start-Sleep -Milliseconds 300
    if ([Win]::GetForegroundWindow() -ne $h) { throw 'could not bring the launcher to the front, so no real mouse test' }
    $v = Box (Find 'Volume'); $y = [int]($v.Top + $v.Height / 2)
    [Win]::Drag([int]($v.Left + $v.Width * 0.36), $y, [int]($v.Left + $v.Width * 0.9), $y - 80)
    Check "a slider drags, even when the pointer wanders off it ($(Setting vol))" ([double](Setting vol) -gt 0.8)
    $before = Setting vol; [Win]::Wheel([int]($v.Left + 50), $y, -120)
    Check 'the wheel scrolls' ($sp.Current.VerticalScrollPercent -gt 3); Check 'and never changes a slider' ((Setting vol) -eq $before)
    $sp.SetScrollPercent(-1, 100); Start-Sleep -Milliseconds 200; $s = Box (Find 'Motion comfort'); $y = [int]($s.Top + $s.Height / 2); $on = [int]($s.Right - 12)
    [Win]::Drag([int]($s.Left + 12), $y, [int]($s.Right - 6), $y); Check 'a switch drags on' ((Setting comfort) -eq '1')
    [Win]::Drag($on, $y, $on - 4, $y); Check 'a small nudge springs back' ((Setting comfort) -eq '1')
    [Win]::Drag($on, $y, $on, $y); Check 'a click turns it off' ((Setting comfort) -eq '0')
    $b = Box $w; $y = [int]($b.Top + 300); [Win]::Drag([int]$b.Right - 3, $y, [int]$b.Right + 147, $y); $c = Box $w
    Check "dragging the right edge resizes ($([int]$b.Width) to $([int]$c.Width))" ([Math]::Abs($c.Width - $b.Width - 150) -lt 12)
  }
  $move.Resize(1800, 1120); $move.Move(321, 123); Start-Sleep -Milliseconds 300; $before = Box $w; $win.Close(); $p.WaitForExit(5000) | Out-Null
  Check 'closes cleanly' ($p.HasExited -and $p.ExitCode -eq 0)
  Open-Launcher; $after = Box $w; Check 'opens again where it was left' ([Math]::Abs($after.Left - $before.Left) -lt 4 -and [Math]::Abs($after.Width - $before.Width) -lt 4)
  Check 'remembers the volume' ([Math]::Abs((Pattern (Find 'Volume') RangeValue).Current.Value - 0.35) -lt 0.001 -or $Mouse)

  '== game, started with the Play button'
  $launcher = $p; (Pattern (Find 'Play') Invoke).Invoke(); $game = $null
  for ($i = 0; $i -lt 60 -and -not $game; $i++) {
    Start-Sleep -Milliseconds 150
    $game = Get-Process UncivilizedGame -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $launcher.StartTime } | Select-Object -First 1
  }
  if (-not $game) { throw 'Play did not start the game' }
  $null = $game.Handle; Attach $game; Start-Sleep 3; Check 'opens in a window' ((([Win]::GetWindowLong($h, -16)) -band 0xC00000) -eq 0xC00000); Shot 'game-normal'
  Check-Frame; Start-Sleep -Milliseconds 500; Shot 'game-max'; $win = Pattern $w Window; $move = Pattern $w Transform
  $win.SetWindowVisualState('Normal'); Start-Sleep -Milliseconds 400; $move.Resize(100, 100); Start-Sleep -Milliseconds 600; $r = Box $w; Shot 'game-small'
  Check "has a sensible smallest size ($([int]$r.Width) x $([int]$r.Height))" ($r.Width -gt 600 -and $r.Height -gt 400)
  $move.Resize(1500, 1000); $move.Move(222, 111); Start-Sleep -Milliseconds 400; $before = Box $w
  [Win]::PostMessage($h, 0x100, [IntPtr]0x7A, [IntPtr]1) | Out-Null; Start-Sleep 1; Check 'F11 goes fullscreen' ((([Win]::GetWindowLong($h, -16)) -band 0xC00000) -eq 0)
  [Win]::PostMessage($h, 0x100, [IntPtr]0x7A, [IntPtr]1) | Out-Null; Start-Sleep 1; $back = Box $w
  Check 'and back to the same window' ([Math]::Abs($back.Left - $before.Left) -lt 4 -and [Math]::Abs($back.Width - $before.Width) -lt 4)
  [Win]::PostMessage($h, 0x10, [IntPtr]0, [IntPtr]0) | Out-Null; $game.WaitForExit(8000) | Out-Null; Check 'closes cleanly' ($game.HasExited -and $game.ExitCode -eq 0)
  $launcher.WaitForExit(5000) | Out-Null; Check 'and the launcher goes with it' $launcher.HasExited
  Attach (Start-Process "$root\dist\UncivilizedGame.exe" -PassThru); $after = Box $w
  Check 'opens again where it was left' ([Math]::Abs($after.Left - $before.Left) -lt 4 -and [Math]::Abs($after.Width - $before.Width) -lt 4)
  [Win]::PostMessage($h, 0x10, [IntPtr]0, [IntPtr]0) | Out-Null; $p.WaitForExit(8000) | Out-Null
} finally {
  foreach ($x in $p, $launcher, $game) { if ($x -and -not $x.HasExited) { $x.Kill(); $x.WaitForExit(3000) | Out-Null } }
  if (Test-Path $data) { Remove-Item -LiteralPath $data -Recurse -Force }
}
if ($script:bad) { "$($script:bad) application checks failed"; exit 1 }
'The launcher and the game window behave.'
