# Reads CoolSynth's window through Windows UI Automation, as a screen reader does, and judges it by package 12's rules
# (docs/design/interface-packages/WP12-keyboard-and-screen-readers.md, "What each kind of control is to a screen reader"):
# every element listed with its control type, name and value; a count of each control type; the faults counted, which
# are an element with no name (text and images may have none), a name that is only a glyph ("x", ">"), a slider with
# neither a range nor a value. Prints PASS or FAIL and exits 0 or 1. With -Press, presses the named element (its Invoke
# pattern); the end check of package 12 leaves it out.
# For a run by hand, with the app already open. Run with Windows PowerShell 5.1 (powershell.exe), which has the UI
# Automation client: powershell -ExecutionPolicy Bypass -File tools/uia-check.ps1
param([string]$Press = '')
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
$proc = Get-Process -Name CoolSynth -ErrorAction Stop | Select-Object -First 1
$A = [System.Windows.Automation.AutomationElement]
$byProcess = New-Object System.Windows.Automation.PropertyCondition($A::ProcessIdProperty, $proc.Id)
$window = $A::RootElement.FindFirst([System.Windows.Automation.TreeScope]::Children, $byProcess)
if ($window -eq $null) { 'No CoolSynth window found.'; exit 1 }
"Window: " + $window.Current.Name
$counts = @{}
$faults = New-Object System.Collections.ArrayList
$mayBeUnnamed = 'Text|Image|Pane|Separator|ScrollBar|TitleBar|MenuBar|Thumb'
$all = $window.FindAll([System.Windows.Automation.TreeScope]::Descendants, [System.Windows.Automation.Condition]::TrueCondition)
foreach ($e in $all) {
    $name = $e.Current.Name
    $kind = $e.Current.ControlType.ProgrammaticName -replace 'ControlType\.', ''
    if ($counts.ContainsKey($kind)) { $counts[$kind] += 1 } else { $counts[$kind] = 1 }
    $value = ''
    $hasRange = $false
    $pattern = $null
    if ($e.TryGetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern, [ref]$pattern)) { $value = $pattern.Current.Value }
    $range = $null
    if ($e.TryGetCurrentPattern([System.Windows.Automation.RangeValuePattern]::Pattern, [ref]$range)) {
        $hasRange = $true
        if ($value -eq '') { $value = [string]$range.Current.Value }
    }
    $flags = @()
    if (-not $e.Current.IsEnabled) { $flags += 'unavailable' }
    if ($e.Current.IsKeyboardFocusable) { $flags += 'focusable' }
    $help = $e.Current.HelpText
    "{0,-12} {1,-40} {2}{3}{4}" -f $kind, $(if ($name -eq '') { '(no name)' } else { '"' + $name + '"' }), $value,
        $(if ($flags.Count -gt 0) { '  {' + ($flags -join ', ') + '}' } else { '' }), $(if ($help) { "  [$help]" } else { '' })
    if ($name.Trim() -eq '' -and $kind -notmatch $mayBeUnnamed) { [void]$faults.Add("no name: $kind") }
    elseif ($name -ne '' -and $name -notmatch '[\p{L}\p{N}]') { [void]$faults.Add("a glyph for a name: $kind ""$name""") }
    if ($kind -eq 'Slider' -and -not $hasRange -and $value -eq '') { [void]$faults.Add("a slider without a range or a value: ""$name""") }
    if ($Press -ne '' -and $name -eq $Press) {
        $invoke = $null
        if ($e.TryGetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern, [ref]$invoke)) { $invoke.Invoke(); "  -> pressed $name" }
        else { "  -> $name has no Invoke pattern" }
    }
}
''
'Control types:'
foreach ($k in ($counts.Keys | Sort-Object)) { "  {0,-12} {1}" -f $k, $counts[$k] }
''
"Elements: " + $all.Count + ", faults: " + $faults.Count
foreach ($f in $faults) { '  ' + $f }
if ($faults.Count -eq 0) { 'PASS'; exit 0 } else { 'FAIL'; exit 1 }
