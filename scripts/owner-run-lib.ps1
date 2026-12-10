# Shared by the owner-run scripts (1.5 stage 17; docs/plans/1.5.md, note
# (18)): vbox-acceptance.ps1, kali-module-iso.ps1, kali-disk.ps1 and
# vbox-disk-prepare.ps1 dot-source it. Two things:
#
#  - Keep-awake: SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED |
#    ES_DISPLAY_REQUIRED) while the run lasts, then ES_CONTINUOUS alone (the
#    normal state) at the end, also after an error. It asks Windows not to
#    sleep or turn the screen off while this PowerShell process runs; no
#    power setting is read or changed, and it ends with the process anyway.
#  - The paste block: the result folder stays on the machine that ran the
#    step; the owner pastes this text instead. Between two marker lines:
#    the script, its start, end and length, then every line the script
#    noted, except that a row ("<name> OK /<text>/") is shortened to its
#    name and number in its group ("<name> #<n> OK") unless it holds a
#    SHA-256; MISSING rows and every other line (the hashes, the report-only
#    lines) stay in full. With -Rows (the acceptance) also each group's row
#    count with its OK and MISSING counts and its first and last row times,
#    and the screens with their differing pixels. Paths are rewritten: the
#    repository as <repo>, %USERPROFILE% as itself, the user and computer
#    names as <user> and <host>. Saved in the result folder and printed.

$script:OwnerRunStart = Get-Date
$script:OwnerRunLog = New-Object System.Collections.Generic.List[object]
$script:KeepAwakeOn = $false

# Each noted line with its time (the acceptance's Note calls it).
function Add-OwnerRunLine([string]$s) { $script:OwnerRunLog.Add([pscustomobject]@{ T = Get-Date; S = $s }) }

function Enable-KeepAwake {
    try {
        if (-not ("MadireOwnerRun.Power" -as [type])) {
            Add-Type -Namespace MadireOwnerRun -Name Power -MemberDefinition '[DllImport("kernel32.dll")] public static extern uint SetThreadExecutionState(uint esFlags);'
        }
        # ES_CONTINUOUS 0x80000000 | ES_DISPLAY_REQUIRED 0x2 | ES_SYSTEM_REQUIRED 0x1
        $prev = [MadireOwnerRun.Power]::SetThreadExecutionState([uint32]2147483651)
        if ($prev -eq 0) { return "keep-awake (report only): NOT on (SetThreadExecutionState returned 0)" }
        $script:KeepAwakeOn = $true
        return "keep-awake (report only): on for the run (SetThreadExecutionState: system and display required; no power setting changed)"
    } catch { return "keep-awake (report only): NOT on ($($_.Exception.Message))" }
}

function Disable-KeepAwake {
    if (-not $script:KeepAwakeOn) { return "keep-awake (report only): was not on" }
    try {
        $null = [MadireOwnerRun.Power]::SetThreadExecutionState([uint32]2147483648)   # ES_CONTINUOUS alone
        $script:KeepAwakeOn = $false
        return "keep-awake (report only): off (the normal state again)"
    } catch { return "keep-awake (report only): off failed ($($_.Exception.Message)); it ends with this PowerShell process" }
}

function ConvertTo-PasteText([string]$s, [string]$Root) {
    # 1.5 stage 17: also each path's form with doubled backslashes
    # (showvminfo's "C:\\Users\\..."), the doubled form first.
    foreach ($p in @(@($Root, '<repo>'), @($env:USERPROFILE, '%USERPROFILE%'))) {
        if (-not $p[0]) { continue }
        $t = $p[0].TrimEnd('\')
        $s = $s -ireplace [regex]::Escape($t.Replace('\', '\\')), $p[1]
        $s = $s -ireplace [regex]::Escape($t), $p[1]
    }
    if ($env:USERNAME) { $s = $s -ireplace ('(?<![A-Za-z0-9_])' + [regex]::Escape($env:USERNAME) + '(?![A-Za-z0-9_])'), '<user>' }
    if ($env:COMPUTERNAME) { $s = $s -ireplace ('(?<![A-Za-z0-9_])' + [regex]::Escape($env:COMPUTERNAME) + '(?![A-Za-z0-9_])'), '<host>' }
    return $s
}

# -Lines: strings, or objects with T (time) and S (the line). -Exit: the
# exit status line. Returns the block's lines (also printed and saved).
function Write-PasteBlock {
    param([string]$Name, [object[]]$Lines, [string]$Exit, [string]$File, [string]$Root, [switch]$Rows)
    $inv = [Globalization.CultureInfo]::InvariantCulture
    $end = Get-Date
    $items = @($Lines | ForEach-Object { if ($_ -is [string]) { [pscustomobject]@{ T = $null; S = $_ } } else { $_ } })
    $out = New-Object System.Collections.Generic.List[string]
    $out.Add("===== MADIRE PASTE BEGIN: $Name =====")
    $out.Add(("script {0}; started {1}; ended {2}; {3} s" -f $Name, $script:OwnerRunStart.ToString("yyyy-MM-dd HH:mm:ss", $inv),
              $end.ToString("yyyy-MM-dd HH:mm:ss", $inv), [int]($end - $script:OwnerRunStart).TotalSeconds))
    $rowRe = '^(\S+)\s+(OK|MISSING)\s+/(.*)$'
    $groups = [ordered]@{}
    $perName = @{}
    $body = New-Object System.Collections.Generic.List[string]
    $screens = New-Object System.Collections.Generic.List[string]
    foreach ($it in $items) {
        $s = [string]$it.S
        $m = [regex]::Match($s, $rowRe)
        $nsl = [regex]::Match($s, '^(\S+): NO SERIAL LOG$')
        if (-not $m.Success -and -not $nsl.Success) { $body.Add($s); continue }
        if ($m.Success) { $rname = $m.Groups[1].Value; $status = $m.Groups[2].Value; $text = $m.Groups[3].Value }
        else { $rname = $nsl.Groups[1].Value; $status = "MISSING"; $text = "NO SERIAL LOG" }
        $perName[$rname] = 1 + [int]$perName[$rname]
        $n = $perName[$rname]
        $g = $rname -replace '-[0-9]+$', ''
        if (-not $groups.Contains($g)) { $groups[$g] = [pscustomobject]@{ Rows = 0; Ok = 0; Missing = 0; First = $it.T; Last = $it.T } }
        $gr = $groups[$g]
        $gr.Rows++
        if ($status -eq "OK") { $gr.Ok++ } else { $gr.Missing++ }
        if ($it.T) { if (-not $gr.First) { $gr.First = $it.T }; $gr.Last = $it.T }
        if ($status -eq "OK" -and $text -notmatch '[0-9a-f]{64}') { $body.Add("$rname #$n OK") } else { $body.Add($s) }
        $px = [regex]::Match($text, '([0-9]+) pixels differ')
        if ($px.Success) {
            $q = [regex]::Match($text, "the screen '([^']+)'")    # the rows' own wording; other apostrophes ("the clock's box") are not names
            $label = if ($q.Success) { "'" + $q.Groups[1].Value + "'" } else { "" }
            $screens.Add((("screen {0} #{1} {2}: {3} pixels differ ({4})" -f $rname, $n, $label, $px.Groups[1].Value, $status) -replace ' +:', ':'))
        }
    }
    if ($Rows) {
        $tot = 0; $totOk = 0; $totMiss = 0
        foreach ($k in $groups.Keys) {
            $gr = $groups[$k]
            $tot += $gr.Rows; $totOk += $gr.Ok; $totMiss += $gr.Missing
            $t1 = if ($gr.First) { $gr.First.ToString("HH:mm:ss", $inv) } else { "?" }
            $t2 = if ($gr.Last) { $gr.Last.ToString("HH:mm:ss", $inv) } else { "?" }
            $out.Add(("group {0}: {1} rows, {2} OK, {3} MISSING; first row {4}, last row {5}" -f $k, $gr.Rows, $gr.Ok, $gr.Missing, $t1, $t2))
        }
        $out.Add(("rows in all: {0}, {1} OK, {2} MISSING" -f $tot, $totOk, $totMiss))
        foreach ($s in $screens) { $out.Add($s) }
        $out.Add("----- every line (OK rows shortened) -----")
    }
    foreach ($s in $body) { $out.Add($s) }
    if (-not $body.Count -or $body[$body.Count - 1] -ne $Exit) { $out.Add($Exit) }   # once, last
    $out.Add("===== MADIRE PASTE END: $Name =====")
    $text = @($out | ForEach-Object { ConvertTo-PasteText $_ $Root })
    $saved = $false
    if ($File) {
        try { [IO.File]::WriteAllText($File, (($text -join "`n") + "`n"), [Text.UTF8Encoding]::new($false)); $saved = $true } catch {}
    }
    Write-Host ""
    foreach ($s in $text) { Write-Host $s }
    if ($saved) {
        Write-Host ""
        Write-Host "The paste block is also in $File; to copy it: Get-Content -Raw '$File' | Set-Clipboard"
    }
    return $text
}
