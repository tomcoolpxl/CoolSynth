Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Assert-PathExists {
    param(
        [Parameter(Mandatory)][string]$Path,
        [Parameter(Mandatory)][string]$Description
    )

    if (-not (Test-Path -LiteralPath $Path)) {
        throw "$Description not found: $Path"
    }
}

function New-CoolSynthBuildContext {
    param(
        [Parameter(Mandatory)][string]$SourceRoot,
        [Parameter(Mandatory)][ValidateSet('Debug', 'Release')][string]$Configuration,
        [string]$TagName = ''
    )

    $resolvedSourceRoot = (Resolve-Path -LiteralPath $SourceRoot).Path
    $configurationKey = $Configuration.ToLowerInvariant()
    $buildDirectory = Join-Path $resolvedSourceRoot "build/ci-$configurationKey"
    $effectiveTagName = if ([string]::IsNullOrWhiteSpace($TagName)) {
        "manual-$configurationKey"
    } else {
        $TagName
    }

    [pscustomobject]@{
        SourceRoot        = $resolvedSourceRoot
        Configuration     = $Configuration
        ConfigurePreset   = "ci-$configurationKey"
        BuildPreset       = "ci-build-$configurationKey"
        BuildDirectory    = $buildDirectory
        LogsDirectory     = Join-Path $buildDirectory 'logs'
        ProjectName       = 'CoolSynth'
        TagName           = $effectiveTagName
        PackageDirectory  = Join-Path $buildDirectory 'packages'
        TestResults       = Join-Path $buildDirectory 'Testing/ctest-results.xml'
        RunnerImage       = if ($env:COOLSYNTH_RUNNER_IMAGE) { $env:COOLSYNTH_RUNNER_IMAGE } elseif ($env:ImageOS) { $env:ImageOS } else { 'local' }
        CommitSha         = if ($env:GITHUB_SHA) { $env:GITHUB_SHA } else { '' }
    }
}

function Invoke-LoggedCommand {
    param(
        [Parameter(Mandatory)][string]$LogPath,
        [Parameter(Mandatory)][scriptblock]$ScriptBlock
    )

    $logDirectory = Split-Path -Path $LogPath -Parent
    if (-not [string]::IsNullOrWhiteSpace($logDirectory)) {
        New-Item -ItemType Directory -Path $logDirectory -Force | Out-Null
    }

    & $ScriptBlock 2>&1 | Tee-Object -FilePath $LogPath
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed. See log: $LogPath"
    }
}

function Invoke-CoolSynthBootstrap {
    param(
        [Parameter(Mandatory)][string]$SourceRoot
    )

    $juceRoot = Join-Path $SourceRoot 'external/JUCE'
    $juceCMake = Join-Path $juceRoot 'CMakeLists.txt'

    if ($env:GITHUB_ACTIONS -ne 'true') {
        Assert-PathExists -Path $juceCMake -Description 'JUCE submodule checkout'
        Write-Host "Using existing JUCE submodule checkout at $juceRoot"
        return
    }

    Push-Location $SourceRoot
    try {
        & git submodule update --init --recursive
        if ($LASTEXITCODE -ne 0) {
            throw 'git submodule update --init --recursive failed.'
        }
    }
    finally {
        Pop-Location
    }
}

function Invoke-CoolSynthConfigure {
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext
    )

    $logPath = Join-Path $BuildContext.LogsDirectory 'configure.log'
    Invoke-LoggedCommand -LogPath $logPath -ScriptBlock {
        Push-Location $BuildContext.SourceRoot
        try {
            & cmake --preset $BuildContext.ConfigurePreset
        }
        finally {
            Pop-Location
        }
    }
}

function Invoke-CoolSynthBuild {
    # Every default target, or only the ones named (the sound runs build the test programs and the levelling tool).
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext,
        [string[]]$Targets = @()
    )

    $logPath = Join-Path $BuildContext.LogsDirectory 'build.log'
    $targetArguments = if ($Targets.Count -gt 0) { @('--target') + $Targets } else { @() }
    Invoke-LoggedCommand -LogPath $logPath -ScriptBlock {
        Push-Location $BuildContext.SourceRoot
        try {
            & cmake --build --preset $BuildContext.BuildPreset --config $BuildContext.Configuration @targetArguments
        }
        finally {
            Pop-Location
        }
    }
}

function Get-CoolSynthTestCommand {
    # The command CTest would run for a test, read from CTest itself, so the script never guesses the program's path.
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext,
        [Parameter(Mandatory)][string]$TestName
    )

    $json = & ctest --test-dir $BuildContext.BuildDirectory -C $BuildContext.Configuration --show-only=json-v1 -R "^$TestName$"
    if ($LASTEXITCODE -ne 0) {
        throw "ctest --show-only failed for $TestName."
    }
    $test = ($json | Out-String | ConvertFrom-Json).tests | Where-Object { $_.name -eq $TestName } | Select-Object -First 1
    if (-not $test -or -not $test.PSObject.Properties['command'] -or -not $test.command) {
        throw "CTest has no command for $TestName."
    }
    $workingDirectory = $BuildContext.BuildDirectory
    if ($test.PSObject.Properties['properties']) {
        $wd = $test.properties | Where-Object { $_.name -eq 'WORKING_DIRECTORY' } | Select-Object -First 1
        if ($wd) { $workingDirectory = $wd.value }
    }
    [pscustomobject]@{
        Program          = $test.command[0]
        Arguments        = @($test.command | Select-Object -Skip 1)
        WorkingDirectory = $workingDirectory
    }
}

function Invoke-CoolSynthTestProgram {
    # One run of a test program with its own environment and its own time limit, as the local procedure runs it
    # (GEMINI.md, D441). CTest's --timeout cannot lift a test's own TIMEOUT property (cmake.org, ctest(1)), so the app's
    # runs go round CTest. Its lines go to the job's log as they come and to LogPath. Returns $true when it passed.
    param(
        [Parameter(Mandatory)][pscustomobject]$Command,
        [Parameter(Mandatory)][string]$Title,
        [Parameter(Mandatory)][hashtable]$Environment,
        [Parameter(Mandatory)][int]$TimeoutSeconds,
        [Parameter(Mandatory)][string]$LogPath,
        # Filled in when given: Outcome, Seconds, ExitCode, TimedOut (the sound runs write them to their results).
        [hashtable]$Report = $null
    )

    New-Item -ItemType Directory -Path (Split-Path -Path $LogPath -Parent) -Force | Out-Null
    $settings = ($Environment.GetEnumerator() | Sort-Object Name | ForEach-Object { "$($_.Name)=$($_.Value)" }) -join ' '
    Write-Host "::group::$Title"
    Write-Host "$Title`: $settings $($Command.Program), limit $TimeoutSeconds s"

    $startInfo = [System.Diagnostics.ProcessStartInfo]::new($Command.Program)
    foreach ($argument in $Command.Arguments) { $startInfo.ArgumentList.Add($argument) }
    $startInfo.WorkingDirectory = $Command.WorkingDirectory
    $startInfo.UseShellExecute = $false
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true
    $startInfo.StandardOutputEncoding = [System.Text.Encoding]::UTF8
    $startInfo.StandardErrorEncoding = [System.Text.Encoding]::UTF8
    foreach ($entry in $Environment.GetEnumerator()) { $startInfo.Environment[$entry.Name] = [string]$entry.Value }

    $log = [System.IO.StreamWriter]::new($LogPath, $false, [System.Text.UTF8Encoding]::new($false))
    $log.AutoFlush = $true
    $timedOut = $false
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    $process = [System.Diagnostics.Process]::Start($startInfo)
    try {
        # Both pipes are read at once, a line at a time, so neither fills and stalls the program.
        $readers = @($process.StandardOutput, $process.StandardError)
        $pending = @($readers[0].ReadLineAsync(), $readers[1].ReadLineAsync())
        while ($pending[0] -or $pending[1]) {
            if ($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds) {
                $timedOut = $true
                $process.Kill($true)
                break
            }
            for ($i = 0; $i -lt 2; ++$i) {
                if ($pending[$i] -and $pending[$i].Wait(100)) {
                    $line = $pending[$i].Result
                    if ($null -eq $line) {
                        $pending[$i] = $null
                    } else {
                        Write-Host $line
                        $log.WriteLine($line)
                        $pending[$i] = $readers[$i].ReadLineAsync()
                    }
                }
            }
        }
        $process.WaitForExit()
    }
    finally {
        $clock.Stop()
        $log.Dispose()
    }

    $seconds = [math]::Round($clock.Elapsed.TotalSeconds)
    $passed = (-not $timedOut) -and $process.ExitCode -eq 0
    $outcome = if ($timedOut) { "stopped at the limit of $TimeoutSeconds s" } elseif ($passed) { 'passed' } else { "failed (exit code $($process.ExitCode))" }
    Write-Host "::endgroup::"
    Write-Host "$Title`: $outcome after $seconds s. Log: $LogPath"
    if (-not $passed) {
        Write-Host "::error::$Title $outcome after $seconds s"
    }
    if ($null -ne $Report) {
        $Report.Outcome = $outcome
        $Report.Seconds = $seconds
        $Report.ExitCode = if ($timedOut) { $null } else { $process.ExitCode }
        $Report.TimedOut = $timedOut
    }
    return $passed
}

function Invoke-CoolSynthTests {
    # Three runs (D454): the engine's suite through CTest, as before; the app's suite without the bank-wide guard; the
    # click run over every sound, which holds the guard (GEMINI.md's release procedure, D441). All three run even when
    # one fails, so a single run of the pipeline shows every failure; the step fails at the end if any did.
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext,
        [int]$SuiteTimeoutSeconds = 6000,
        [int]$ClickTimeoutSeconds = 4500
    )

    $testingDirectory = Split-Path -Path $BuildContext.TestResults -Parent
    New-Item -ItemType Directory -Path $testingDirectory -Force | Out-Null
    $failed = @()

    # The engine's suite: CTest with its JUnit file, as the pipeline ran it for 0.8.0.
    $logPath = Join-Path $BuildContext.LogsDirectory 'ctest.log'
    try {
        Invoke-LoggedCommand -LogPath $logPath -ScriptBlock {
            Push-Location $BuildContext.SourceRoot
            try {
                & ctest --test-dir $BuildContext.BuildDirectory `
                    -C $BuildContext.Configuration `
                    -R '^CoolSynthEngineTests$' `
                    --no-tests=error `
                    --output-on-failure `
                    --output-junit $BuildContext.TestResults
            }
            finally {
                Pop-Location
            }
        }
        Assert-PathExists -Path $BuildContext.TestResults -Description 'CTest JUnit results'
    }
    catch {
        Write-Host "::error::The engine's suite failed. See $logPath"
        $failed += "the engine's suite"
    }

    # The app's two runs. COOLSYNTH_TIMING_SCALE widens the paint and frame-time limits on a shared runner once the
    # tests read it (D454); until then it changes nothing.
    $app = Get-CoolSynthTestCommand -BuildContext $BuildContext -TestName 'CoolSynthMidiLearnTests'
    $timing = if ($env:COOLSYNTH_TIMING_SCALE) { $env:COOLSYNTH_TIMING_SCALE } else { '3' }

    $suitePassed = Invoke-CoolSynthTestProgram -Command $app -Title "The app's suite without the bank-wide guard" `
        -Environment @{ COOLSYNTH_TEST_SKIP = 'bank-wide guard'; COOLSYNTH_TIMING_SCALE = $timing } `
        -TimeoutSeconds $SuiteTimeoutSeconds -LogPath (Join-Path $BuildContext.LogsDirectory 'app-suite.log')
    if (-not $suitePassed) { $failed += "the app's suite" }

    $clickPassed = Invoke-CoolSynthTestProgram -Command $app -Title 'The click run over every sound' `
        -Environment @{ COOLSYNTH_CLICK_ALL = '1'; COOLSYNTH_TEST_ONLY = 'Click detector'; COOLSYNTH_TIMING_SCALE = $timing } `
        -TimeoutSeconds $ClickTimeoutSeconds -LogPath (Join-Path $BuildContext.LogsDirectory 'click-run.log')
    if (-not $clickPassed) { $failed += 'the click run' }

    if ($failed.Count -gt 0) {
        throw "Tests failed: $($failed -join ', '). The logs are in $($BuildContext.LogsDirectory)."
    }
}

function Get-CoolSynthArtifactPaths {
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext
    )

    $artifactRoot = Join-Path $BuildContext.BuildDirectory "$($BuildContext.ProjectName)_artefacts/$($BuildContext.Configuration)"
    $standaloneDirectory = Join-Path $artifactRoot 'Standalone'
    $standaloneExe = Join-Path $standaloneDirectory "$($BuildContext.ProjectName).exe"
    $standalonePdb = Join-Path $standaloneDirectory "$($BuildContext.ProjectName).pdb"
    $vst3Bundle = Join-Path (Join-Path $artifactRoot 'VST3') "$($BuildContext.ProjectName).vst3"
    $clapFile = Join-Path (Join-Path $artifactRoot 'CLAP') "$($BuildContext.ProjectName).clap"

    Assert-PathExists -Path $standaloneExe -Description 'Standalone executable'
    Assert-PathExists -Path $vst3Bundle -Description 'VST3 bundle'
    Assert-PathExists -Path $clapFile -Description 'CLAP plugin'
    # No test results are asked for: the release pipeline builds and packages without running the tests (D457).

    [pscustomobject]@{
        StandaloneDirectory = $standaloneDirectory
        StandaloneExe       = $standaloneExe
        StandalonePdb       = if (Test-Path -LiteralPath $standalonePdb) { $standalonePdb } else { $null }
        Vst3Bundle          = $vst3Bundle
        ClapFile            = $clapFile
        TestResults        = if (Test-Path -LiteralPath $BuildContext.TestResults) { $BuildContext.TestResults } else { $null }
    }
}

function New-CoolSynthReleasePackages {
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext,
        [Parameter(Mandatory)][pscustomobject]$ArtifactPaths
    )

    if (Test-Path -LiteralPath $BuildContext.PackageDirectory) {
        Remove-Item -LiteralPath $BuildContext.PackageDirectory -Recurse -Force
    }

    New-Item -ItemType Directory -Path $BuildContext.PackageDirectory -Force | Out-Null

    $stagingRoot = Join-Path $BuildContext.PackageDirectory '.staging'
    $standaloneStage = Join-Path $stagingRoot 'standalone'
    $vst3Stage = Join-Path $stagingRoot 'vst3'
    New-Item -ItemType Directory -Path $standaloneStage -Force | Out-Null
    New-Item -ItemType Directory -Path $vst3Stage -Force | Out-Null

    Get-ChildItem -LiteralPath $ArtifactPaths.StandaloneDirectory -Force |
        Where-Object { $_.Name -ne "$($BuildContext.ProjectName).pdb" } |
        Copy-Item -Destination $standaloneStage -Recurse -Force

    Copy-Item -LiteralPath $ArtifactPaths.Vst3Bundle -Destination $vst3Stage -Recurse -Force
    # The licence and the notices travel with each zip (THIRD_PARTY_NOTICES.txt asks for that of every copy).
    $notices = @(
        (Join-Path $BuildContext.SourceRoot 'LICENSE'),
        (Join-Path $BuildContext.SourceRoot 'THIRD_PARTY_NOTICES.txt')
    )
    Copy-Item -LiteralPath $notices[0] -Destination (Join-Path $standaloneStage 'LICENSE.txt') -Force
    Copy-Item -LiteralPath $notices[1] -Destination $standaloneStage -Force
    Copy-Item -LiteralPath $notices[0] -Destination (Join-Path $vst3Stage 'LICENSE.txt') -Force
    Copy-Item -LiteralPath $notices[1] -Destination $vst3Stage -Force

    $standaloneZip = Join-Path $BuildContext.PackageDirectory "$($BuildContext.ProjectName)-windows-x64-standalone-$($BuildContext.TagName).zip"
    $vst3Zip = Join-Path $BuildContext.PackageDirectory "$($BuildContext.ProjectName)-windows-x64-vst3-$($BuildContext.TagName).zip"

    $standalonePayload = @(Get-ChildItem -LiteralPath $standaloneStage -Force | Select-Object -ExpandProperty FullName)
    if ($standalonePayload.Count -eq 0) {
        throw "Standalone package staging directory is empty: $standaloneStage"
    }

    Compress-Archive -Path $standalonePayload -DestinationPath $standaloneZip -CompressionLevel Optimal -Force
    Compress-Archive -Path @(Get-ChildItem -LiteralPath $vst3Stage -Force | Select-Object -ExpandProperty FullName) -DestinationPath $vst3Zip -CompressionLevel Optimal -Force

    # The CLAP is one file (D216), with the licence and the notices beside it.
    $clapZip = Join-Path $BuildContext.PackageDirectory "$($BuildContext.ProjectName)-windows-x64-clap-$($BuildContext.TagName).zip"
    Compress-Archive -Path (@($ArtifactPaths.ClapFile) + @(Join-Path $vst3Stage 'LICENSE.txt') + @(Join-Path $vst3Stage 'THIRD_PARTY_NOTICES.txt')) -DestinationPath $clapZip -CompressionLevel Optimal -Force

    Assert-PathExists -Path $standaloneZip -Description 'Standalone zip'
    Assert-PathExists -Path $vst3Zip -Description 'VST3 zip'
    Assert-PathExists -Path $clapZip -Description 'CLAP zip'

    Remove-Item -LiteralPath $stagingRoot -Recurse -Force

    @(
        [pscustomobject]@{
            LogicalName = 'standalone'
            FileName    = Split-Path -Path $standaloneZip -Leaf
            FilePath    = $standaloneZip
            Sha256      = (Get-FileHash -LiteralPath $standaloneZip -Algorithm SHA256).Hash.ToLowerInvariant()
        }
        [pscustomobject]@{
            LogicalName = 'vst3'
            FileName    = Split-Path -Path $vst3Zip -Leaf
            FilePath    = $vst3Zip
            Sha256      = (Get-FileHash -LiteralPath $vst3Zip -Algorithm SHA256).Hash.ToLowerInvariant()
        }
        [pscustomobject]@{
            LogicalName = 'clap'
            FileName    = Split-Path -Path $clapZip -Leaf
            FilePath    = $clapZip
            Sha256      = (Get-FileHash -LiteralPath $clapZip -Algorithm SHA256).Hash.ToLowerInvariant()
        }
    )
}

function New-CoolSynthInstaller {
    # The Windows installer (D209): installer/CoolSynth.iss compiled with Inno Setup 6.5 or newer (ISCC on the PATH,
    # or in its usual folder). Its version is the project's (CMakeLists.txt); the file is named after the tag.
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext
    )

    $iscc = (Get-Command ISCC -ErrorAction SilentlyContinue).Source
    if (-not $iscc) {
        $iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe") |
            Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    }
    if (-not $iscc) {
        throw 'Inno Setup (ISCC) not found: install Inno Setup 6.5 or newer.'
    }

    $cmake = Get-Content -LiteralPath (Join-Path $BuildContext.SourceRoot 'CMakeLists.txt') -Raw
    if ($cmake -notmatch 'project\(\s*CoolSynth\s+VERSION\s+(\d+\.\d+\.\d+)') {
        throw 'No project version in CMakeLists.txt.'
    }
    $version = $Matches[1]
    # A pre-release tag's part ("-rc.1" of v1.0.0-rc.1) is shown in the setup's title and in Windows' list of apps;
    # the file version keeps the digits (CMakeLists.txt checks that the tag matches them).
    $displayVersion = if ($BuildContext.TagName -match "^v$([regex]::Escape($version))(-[0-9A-Za-z.]+)$") { "$version$($Matches[1])" } else { $version }
    $buildDir = Join-Path $BuildContext.BuildDirectory "$($BuildContext.ProjectName)_artefacts/$($BuildContext.Configuration)"
    $baseName = "$($BuildContext.ProjectName)-Setup-$($BuildContext.TagName)"
    $script = Join-Path $BuildContext.SourceRoot 'installer/CoolSynth.iss'

    $packageDir = $BuildContext.PackageDirectory
    # ISCC's lines go to the screen and the log, not into this function's result (which must be the one package).
    Invoke-LoggedCommand -LogPath (Join-Path $BuildContext.LogsDirectory 'installer.log') -ScriptBlock {
        & $iscc "/DAppVersion=$version" "/DAppDisplayVersion=$displayVersion" "/DBuildDir=$buildDir" "/O$packageDir" "/F$baseName" $script
    } | Out-Host

    $installer = Join-Path $BuildContext.PackageDirectory "$baseName.exe"
    Assert-PathExists -Path $installer -Description 'Installer'
    [pscustomobject]@{
        LogicalName = 'installer'
        FileName    = Split-Path -Path $installer -Leaf
        FilePath    = $installer
        Sha256      = (Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash.ToLowerInvariant()
    }
}

function Write-CoolSynthChecksumFile {
    param(
        [Parameter(Mandatory)][array]$PackagedAssets,
        [Parameter(Mandatory)][string]$DestinationPath
    )

    $lines = foreach ($asset in $PackagedAssets) {
        '{0} *{1}' -f $asset.Sha256, $asset.FileName
    }

    Set-Content -LiteralPath $DestinationPath -Value $lines -Encoding ascii
    Assert-PathExists -Path $DestinationPath -Description 'Checksum file'
}

function Write-CoolSynthReleaseManifest {
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext,
        [Parameter(Mandatory)][array]$PackagedAssets,
        [Parameter(Mandatory)][string]$DestinationPath
    )

    $standaloneAsset = $PackagedAssets | Where-Object { $_.LogicalName -eq 'standalone' } | Select-Object -First 1
    $vst3Asset = $PackagedAssets | Where-Object { $_.LogicalName -eq 'vst3' } | Select-Object -First 1
    $checksumFileName = "$($BuildContext.ProjectName)-windows-x64-sha256-$($BuildContext.TagName).txt"

    $manifest = [pscustomobject]@{
        TagName         = $BuildContext.TagName
        CommitSha       = $BuildContext.CommitSha
        RunnerImage     = $BuildContext.RunnerImage
        Configuration   = $BuildContext.Configuration
        StandaloneAsset = $standaloneAsset.FileName
        Vst3Asset       = $vst3Asset.FileName
        ClapAsset       = ($PackagedAssets | Where-Object { $_.LogicalName -eq 'clap' } | Select-Object -First 1).FileName
        InstallerAsset  = ($PackagedAssets | Where-Object { $_.LogicalName -eq 'installer' } | Select-Object -First 1).FileName
        ChecksumFile    = $checksumFileName
        GeneratedAtUtc  = (Get-Date).ToUniversalTime().ToString('o')
    }

    $manifest | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $DestinationPath -Encoding utf8
    Assert-PathExists -Path $DestinationPath -Description 'Release manifest'
}

function Test-CoolSynthPrereleaseTag {
    param(
        [Parameter(Mandatory)][string]$TagName
    )

    return $TagName -match '^v\d+\.\d+\.\d+-'
}

# ---- The sound runs on GitHub (.github/workflows/sound-runs.yml, docs/design/interface-packages/WP20-...) ----------
# One build job hands its programs to test jobs that each run one shard of one run; a last job checks that the shards
# together covered every sound and every group, and writes the summary. scripts/ci/SoundRuns.ps1 and
# SoundRunsSummary.ps1 call these.

# The app's groups held to times on the clock (paint frames, a key's place against the timer): they fail under load
# (TODO 45, 56), so they run alone on a runner of their own, with one retry of a group that failed.
$script:CoolSynthTimingGroups = @(
    'Latency'
)

# The runs the summary expects a result from.
$script:CoolSynthSoundRuns = @('engine', 'levelling', 'click', 'determinism', 'app', 'timing')

function Get-CoolSynthSoundRunsManifestPath {
    param([Parameter(Mandatory)][pscustomobject]$BuildContext)

    Join-Path $BuildContext.BuildDirectory 'sound-runs-manifest.json'
}

function ConvertTo-CoolSynthRelativePath {
    param(
        [Parameter(Mandatory)][string]$Root,
        [Parameter(Mandatory)][string]$Path
    )

    [System.IO.Path]::GetRelativePath($Root, (Resolve-Path -LiteralPath $Path).Path).Replace('\', '/')
}

function New-CoolSynthSoundRunsBundle {
    # What the test jobs need from the build, copied to build/sound-runs-bundle at the paths they have in the checkout:
    # the engine's and the app's test programs and the levelling tool, each with its .pdb (a crash prints names), the
    # VST3 and the CLAP that "Hosted VST3" and "Hosted CLAP" load from the paths baked in at configure time (the VST3
    # a folder, the CLAP one file on Windows), and a manifest with the checkout's path and commit, which each test job
    # compares with its own before it runs anything.
    param([Parameter(Mandatory)][pscustomobject]$BuildContext)

    $root = $BuildContext.SourceRoot
    $configuration = $BuildContext.Configuration
    $programs = [ordered]@{
        App        = (Get-CoolSynthTestCommand -BuildContext $BuildContext -TestName 'CoolSynthMidiLearnTests').Program
        Engine     = (Get-CoolSynthTestCommand -BuildContext $BuildContext -TestName 'CoolSynthEngineTests').Program
        Normalizer = Join-Path $BuildContext.BuildDirectory "CoolSynthPresetNormalizer_artefacts/$configuration/CoolSynthPresetNormalizer.exe"
    }
    $vst3 = Join-Path $BuildContext.BuildDirectory "$($BuildContext.ProjectName)_artefacts/$configuration/VST3/$($BuildContext.ProjectName).vst3"
    $clap = Join-Path $BuildContext.BuildDirectory "$($BuildContext.ProjectName)_artefacts/$configuration/CLAP/$($BuildContext.ProjectName).clap"
    foreach ($entry in $programs.GetEnumerator()) {
        Assert-PathExists -Path $entry.Value -Description "The $($entry.Key) program"
    }
    Assert-PathExists -Path $vst3 -Description 'The VST3 bundle'
    Assert-PathExists -Path $clap -Description 'The CLAP plugin'

    $commit = (& git -C $root rev-parse HEAD | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or -not $commit) {
        throw 'git rev-parse HEAD failed.'
    }

    $manifest = [ordered]@{
        SourceRoot    = $root
        Commit        = $commit
        Configuration = $configuration
        Programs      = [ordered]@{}
        Vst3          = ConvertTo-CoolSynthRelativePath -Root $root -Path $vst3
        Clap          = ConvertTo-CoolSynthRelativePath -Root $root -Path $clap
    }
    foreach ($entry in $programs.GetEnumerator()) {
        $manifest.Programs[$entry.Key] = ConvertTo-CoolSynthRelativePath -Root $root -Path $entry.Value
    }
    $manifestPath = Get-CoolSynthSoundRunsManifestPath -BuildContext $BuildContext
    $manifest | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $manifestPath -Encoding utf8

    $bundle = Join-Path $root 'build/sound-runs-bundle'
    if (Test-Path -LiteralPath $bundle) {
        Remove-Item -LiteralPath $bundle -Recurse -Force
    }
    $files = @($manifestPath, $vst3, $clap) + @($programs.Values)
    foreach ($program in @($programs.Values)) {
        $pdb = [System.IO.Path]::ChangeExtension($program, '.pdb')
        if (Test-Path -LiteralPath $pdb) { $files += $pdb }
    }
    foreach ($file in $files) {
        $target = Join-Path $bundle (ConvertTo-CoolSynthRelativePath -Root $root -Path $file)
        New-Item -ItemType Directory -Path (Split-Path -Path $target -Parent) -Force | Out-Null
        Copy-Item -LiteralPath $file -Destination $target -Recurse -Force
    }

    $bytes = (Get-ChildItem -LiteralPath $bundle -Recurse -File | Measure-Object -Property Length -Sum).Sum
    Write-Host ("The programs for the runs: {0:N0} MB in {1}, commit {2}" -f ($bytes / 1MB), $bundle, $commit)
    Get-ChildItem -LiteralPath $bundle -Recurse -File | ForEach-Object {
        Write-Host ("  {0,8:N1} MB  {1}" -f ($_.Length / 1MB), (ConvertTo-CoolSynthRelativePath -Root $bundle -Path $_.FullName))
    }
    if ($env:GITHUB_OUTPUT) {
        "commit=$commit" | Out-File -FilePath $env:GITHUB_OUTPUT -Append -Encoding utf8
    }
}

function Import-CoolSynthSoundRunsBundle {
    # The build job's programs, downloaded into this checkout: the same path and the same commit, or nothing runs. The
    # programs carry the checkout's path in them (the test data, the engine's references, the VST3, the CLAP), so a
    # test job on another path would read nothing there and fail in ways that say nothing about the sound.
    param([Parameter(Mandatory)][pscustomobject]$BuildContext)

    $manifestPath = Get-CoolSynthSoundRunsManifestPath -BuildContext $BuildContext
    Assert-PathExists -Path $manifestPath -Description "The build job's manifest (was the programs artefact downloaded?)"
    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json

    if ($manifest.SourceRoot -ne $BuildContext.SourceRoot) {
        throw "The programs were built in $($manifest.SourceRoot) and this job checked out in $($BuildContext.SourceRoot): the paths baked in at configure time would not exist."
    }
    if ($manifest.Configuration -ne $BuildContext.Configuration) {
        throw "The programs are a $($manifest.Configuration) build, this job was asked for $($BuildContext.Configuration)."
    }
    $commit = (& git -C $BuildContext.SourceRoot rev-parse HEAD | Out-String).Trim()
    if ($commit -ne $manifest.Commit) {
        throw "The programs are of commit $($manifest.Commit), this job checked out $commit."
    }

    $programs = @{}
    foreach ($property in $manifest.Programs.PSObject.Properties) {
        $path = Join-Path $BuildContext.SourceRoot $property.Value
        Assert-PathExists -Path $path -Description "The $($property.Name) program"
        $programs[$property.Name] = $path
    }
    Assert-PathExists -Path (Join-Path $BuildContext.SourceRoot $manifest.Vst3) -Description 'The VST3 bundle'
    Assert-PathExists -Path (Join-Path $BuildContext.SourceRoot $manifest.Clap) -Description 'The CLAP plugin'

    [pscustomobject]@{
        Programs = $programs
        Commit   = $manifest.Commit
    }
}

function Install-CoolSynthReleasedLibrary {
    # The recorded instruments as a player gets them: the zips installer/Instruments.iss names (the Hugging Face
    # dataset's), each checked against the SHA-256 written there and unpacked in the installer's order. Returns the
    # library's root (the zips hold a Library folder).
    param(
        [Parameter(Mandatory)][string]$SourceRoot,
        [Parameter(Mandatory)][string]$Destination
    )

    $iss = Join-Path $SourceRoot 'installer/Instruments.iss'
    Assert-PathExists -Path $iss -Description 'The installer''s instrument list'
    $entries = @(foreach ($line in Get-Content -LiteralPath $iss) {
        if ($line -match '^Source:\s*"(?<url>https://[^"]+)";.*\bHash:\s*"(?<hash>[0-9a-fA-F]{64})"') {
            [pscustomobject]@{ Url = $Matches.url; Hash = $Matches.hash.ToLowerInvariant() }
        }
    })
    if ($entries.Count -eq 0) {
        throw "No instrument zips found in $iss."
    }

    # Windows' own curl and tar (bsdtar, which reads zips); Git's tar earlier on the PATH would not.
    $curl = Join-Path $env:SystemRoot 'System32/curl.exe'
    $tar = Join-Path $env:SystemRoot 'System32/tar.exe'
    Assert-PathExists -Path $curl -Description 'curl'
    Assert-PathExists -Path $tar -Description 'tar'

    if (Test-Path -LiteralPath $Destination) {
        Remove-Item -LiteralPath $Destination -Recurse -Force
    }
    New-Item -ItemType Directory -Path $Destination -Force | Out-Null
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    $total = 0
    foreach ($entry in $entries) {
        $zip = Join-Path $Destination ([System.IO.Path]::GetFileName(([uri]$entry.Url).AbsolutePath))
        & $curl --location --fail --silent --show-error --retry 3 --retry-delay 10 --output $zip $entry.Url
        if ($LASTEXITCODE -ne 0) {
            throw "Downloading $($entry.Url) failed (curl exit code $LASTEXITCODE)."
        }
        $hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($hash -ne $entry.Hash) {
            throw "$zip has SHA-256 $hash, the installer's list says $($entry.Hash)."
        }
        $total += (Get-Item -LiteralPath $zip).Length
        & $tar -xf $zip -C $Destination
        if ($LASTEXITCODE -ne 0) {
            throw "Unpacking $zip failed (tar exit code $LASTEXITCODE)."
        }
        Remove-Item -LiteralPath $zip -Force
        Write-Host ("  {0}: checked and unpacked, {1:N0} s so far" -f (Split-Path -Path $zip -Leaf), $clock.Elapsed.TotalSeconds)
    }
    $library = Join-Path $Destination 'Library'
    Assert-PathExists -Path $library -Description 'The unpacked library'
    Write-Host ("The released library: {0} zips, {1:N0} MB, in {2:N0} s, at {3}" -f $entries.Count, ($total / 1MB), $clock.Elapsed.TotalSeconds, $library)
    return $library
}

function Read-CoolSynthRunLog {
    # What a run's log says: the groups chosen (the test program prints them when a selection is set), the groups
    # started and failed, the shard of the bank it took, the levelling tool's count of sounds needing a new level.
    param([Parameter(Mandatory)][string]$LogPath)

    $read = [ordered]@{
        Chosen       = $null
        GroupsTotal  = $null
        ChosenNames  = @()
        Started      = 0
        FailedGroups = @()
        Sound        = $null
        Adjusted     = $null
        GroupSeconds = @()
    }
    if (-not (Test-Path -LiteralPath $LogPath)) {
        return [pscustomobject]$read
    }
    $current = ''
    foreach ($line in Get-Content -LiteralPath $LogPath) {
        if ($null -eq $read.Chosen -and $line -match '^Chosen (\d+) of (\d+) groups:') {
            $read.Chosen = [int]$Matches[1]
            $read.GroupsTotal = [int]$Matches[2]
        }
        elseif ($line -match '^  chosen: (.+)$') {
            $read.ChosenNames += $Matches[1]
        }
        elseif ($line -match '^Starting tests in: (.+?) / ') {
            $read.Started++
            $current = $Matches[1]
        }
        elseif ($line -match '^FAILED!!') {
            # JUCE's runner closes a group's part before it prints the next one's start: the failure is $current's.
            if ($current -and $read.FailedGroups -notcontains $current) { $read.FailedGroups += $current }
        }
        elseif ($null -eq $read.Sound -and $line -match '^sound shard (\d+)/(\d+): (\d+) of (\d+) sounds') {
            $read.Sound = [pscustomobject]@{ Shard = [int]$Matches[1]; Shards = [int]$Matches[2]; Taken = [int]$Matches[3]; Total = [int]$Matches[4] }
        }
        elseif ($line -match '^(\d+) of (\d+) presets need a non-trivial adjustment') {
            $read.Adjusted = [int]$Matches[1]
        }
        elseif ($line -match '^group seconds: ([0-9.]+)  (.+)$') {
            $read.GroupSeconds += "$($Matches[2]): $($Matches[1]) s"
        }
    }
    [pscustomobject]$read
}

function Invoke-CoolSynthSoundRun {
    # One shard of one run, its checks, and its result file (build/sound-runs/<run>-<k>-of-<n>.json) for the summary.
    # It fails loudly: a missing program, no group or no sound chosen, a run stopped at its limit, a guard not chosen,
    # a sound that needs a new level, each is a failure with its reason.
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext,
        [Parameter(Mandatory)][ValidateSet('engine', 'levelling', 'click', 'determinism', 'app', 'timing')][string]$Run,
        [int]$Shard = 1,
        [int]$Shards = 1,
        [Parameter(Mandatory)][int]$TimeoutMinutes
    )

    if ($Shards -lt 1 -or $Shard -lt 1 -or $Shard -gt $Shards) {
        throw "Shard $Shard of $Shards is not a shard."
    }
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    # The program's own limit: the job's, less five minutes for the checkout before and the logs' upload after, so the
    # program is stopped here, with its log, before GitHub stops the job.
    $limit = { [int][math]::Max(60, $TimeoutMinutes * 60 - 300 - $clock.Elapsed.TotalSeconds) }
    $id = "$Run-$Shard-of-$Shards"
    $shardText = "$Shard/$Shards"
    $outputDirectory = Join-Path $BuildContext.SourceRoot 'build/sound-runs'
    New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
    $logPath = Join-Path $outputDirectory "$id.log"
    $problems = [System.Collections.Generic.List[string]]::new()
    $notes = [System.Collections.Generic.List[string]]::new()
    $result = [ordered]@{
        Run           = $Run
        Shard         = $Shard
        Shards        = $Shards
        Commit        = ''
        Configuration = $BuildContext.Configuration
        Passed        = $false
        Outcome       = 'not run'
        Seconds       = 0
        Chosen        = @()
        GroupsTotal   = $null
        Sound         = $null
        GroupSeconds  = @()
        Notes         = @()
        Problems      = @()
    }

    try {
        $bundle = Import-CoolSynthSoundRunsBundle -BuildContext $BuildContext
        $result.Commit = $bundle.Commit
        $exactTiming = @($script:CoolSynthTimingGroups | ForEach-Object { "=$_" })
        $command = [pscustomobject]@{
            Program          = $bundle.Programs.App
            Arguments        = @()
            WorkingDirectory = $BuildContext.BuildDirectory # as CTest runs it
        }
        switch ($Run) {
            'engine' {
                $command.Program = $bundle.Programs.Engine
                $command.WorkingDirectory = Split-Path -Path $bundle.Programs.Engine -Parent
                $environment = @{}
            }
            'app' {
                # Everything but what has a run of its own: the click groups (the click run holds them with every
                # sound, a superset of the suite's every third), determinism, the timing groups.
                $environment = @{
                    COOLSYNTH_TEST_SKIP  = (@('Click detector', '=Determinism') + $exactTiming) -join '|'
                    COOLSYNTH_TEST_SHARD = $shardText
                }
            }
            'determinism' {
                $environment = @{ COOLSYNTH_TEST_ONLY = '=Determinism'; COOLSYNTH_SOUND_SHARD = $shardText }
            }
            'click' {
                $environment = @{ COOLSYNTH_TEST_ONLY = 'Click detector'; COOLSYNTH_CLICK_ALL = '1'; COOLSYNTH_SOUND_SHARD = $shardText }
            }
            'timing' {
                $environment = @{ COOLSYNTH_TEST_ONLY = $exactTiming -join '|' }
            }
            'levelling' {
                $library = Install-CoolSynthReleasedLibrary -SourceRoot $BuildContext.SourceRoot -Destination (Join-Path $BuildContext.SourceRoot 'build/sound-runs-library')
                $command.Program = $bundle.Programs.Normalizer
                # Four jobs on the runner's four processors; each takes about 0.7 GB at its peak (TODO 49), the
                # runner has 16 GB.
                $command.Arguments = @('--shard', $shardText, '--threads', '4')
                $command.WorkingDirectory = $outputDirectory # where it writes preset_loudness.csv
                $environment = @{ COOLSYNTH_LIBRARY = $library }
            }
        }

        $report = @{}
        $passed = Invoke-CoolSynthTestProgram -Command $command -Title $id -Environment $environment -TimeoutSeconds (& $limit) -LogPath $logPath -Report $report
        $result.Outcome = $report.Outcome
        $read = Read-CoolSynthRunLog -LogPath $logPath
        $result.Chosen = @($read.ChosenNames)
        $result.GroupsTotal = $read.GroupsTotal
        $result.Sound = $read.Sound
        $result.GroupSeconds = @($read.GroupSeconds)

        # One retry for the timing groups: only the ones that failed, in a fresh program, as Surge XT's CI reruns its
        # failed tests once.
        if ($Run -eq 'timing' -and -not $passed -and -not $report.TimedOut -and $read.FailedGroups.Count -gt 0) {
            $failedFirst = @($read.FailedGroups)
            Write-Host "::warning::$id`: failed in $($failedFirst -join ', '); one retry of those"
            $retryLog = Join-Path $outputDirectory "$id-retry.log"
            $retryReport = @{}
            $passed = Invoke-CoolSynthTestProgram -Command $command -Title "$id, retry" `
                -Environment @{ COOLSYNTH_TEST_ONLY = (@($failedFirst | ForEach-Object { "=$_" }) -join '|') } `
                -TimeoutSeconds (& $limit) -LogPath $retryLog -Report $retryReport
            $result.Outcome = "$($report.Outcome), retry $($retryReport.Outcome)"
            $retryRead = Read-CoolSynthRunLog -LogPath $retryLog
            if ($passed) {
                $notes.Add("passed on the retry: $($failedFirst -join ', ')")
            } else {
                $problems.Add("failed again on the retry: $(@($retryRead.FailedGroups) -join ', ')")
            }
        }

        if (-not $passed) {
            $problems.Add("the program $($result.Outcome)")
        }
        if ($Run -ne 'levelling' -and $read.Started -eq 0) {
            $problems.Add('no test started')
        }
        if ($Run -in @('app', 'determinism', 'click', 'timing')) {
            if (-not $read.Chosen) {
                $problems.Add('no group chosen')
            }
        }
        if ($Run -eq 'click' -and $read.ChosenNames -notcontains 'Click detector: the bank-wide guard') {
            $problems.Add('the bank-wide guard was not chosen')
        }
        if ($Run -eq 'timing') {
            $missing = @($script:CoolSynthTimingGroups | Where-Object { $read.ChosenNames -notcontains $_ })
            if ($missing.Count -gt 0) {
                $problems.Add("timing groups not found by name (renamed?): $($missing -join ', ')")
            }
        }
        if ($Run -in @('click', 'determinism', 'levelling')) {
            if ($null -eq $read.Sound) {
                $problems.Add('no "sound shard" line: the program did not take its shard of the bank')
            } elseif ($read.Sound.Taken -eq 0 -or $read.Sound.Shard -ne $Shard -or $read.Sound.Shards -ne $Shards) {
                $problems.Add("the program took $($read.Sound.Taken) sounds as shard $($read.Sound.Shard)/$($read.Sound.Shards)")
            }
        }
        if ($Run -eq 'levelling') {
            $csv = Join-Path $outputDirectory 'preset_loudness.csv'
            if (Test-Path -LiteralPath $csv) {
                $kept = Join-Path $outputDirectory "$id-loudness.csv"
                Move-Item -LiteralPath $csv -Destination $kept -Force
                $changed = @(Import-Csv -LiteralPath $kept | Where-Object { [math]::Abs([double]$_.delta_db) -gt 0.25 })
                foreach ($row in $changed) {
                    $notes.Add("$($row.preset): master $($row.old_master_db) -> $($row.new_master_db) dB")
                }
            }
            if ($null -eq $read.Adjusted) {
                $problems.Add('no count of sounds needing a new level')
            } elseif ($read.Adjusted -gt 0) {
                $problems.Add("$($read.Adjusted) sounds need a new level (in the notes and $id-loudness.csv)")
            }
        }
    }
    catch {
        $problems.Add($_.Exception.Message)
    }
    finally {
        $result.Seconds = [math]::Round($clock.Elapsed.TotalSeconds)
        $result.Notes = @($notes)
        $result.Problems = @($problems)
        $result.Passed = $problems.Count -eq 0
        $result | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $outputDirectory "$id.json") -Encoding utf8
    }

    foreach ($note in $notes) { Write-Host "$id`: $note" }
    if ($problems.Count -gt 0) {
        foreach ($problem in $problems) { Write-Host "::error::$id`: $problem" }
        throw "$id failed: $($problems -join '; ')"
    }
    Write-Host "$id passed in $($result.Seconds) s."
}

function Write-CoolSynthSoundRunsSummary {
    # The last job: one line per job with its result and time (from GitHub's jobs API, else from the result files),
    # the totals, and the checks across shards: every shard reported and passed, the shards of the bank add up to the
    # whole bank, and every group of the app's test program ran in some job. Throws when anything failed.
    param(
        [Parameter(Mandatory)][string]$LogsDirectory,
        [string]$BuildResult = '',
        [string]$RunResult = ''
    )

    $problems = [System.Collections.Generic.List[string]]::new()
    $lines = [System.Collections.Generic.List[string]]::new()
    $formatSeconds = { param([double]$s) $whole = [int][math]::Round($s); '{0} min {1:00} s' -f [math]::Floor($whole / 60), ($whole % 60) }

    $results = @()
    if (Test-Path -LiteralPath $LogsDirectory) {
        $results = @(Get-ChildItem -LiteralPath $LogsDirectory -Recurse -File |
            Where-Object { $_.Name -match '^[a-z]+-\d+-of-\d+\.json$' } |
            ForEach-Object { Get-Content -LiteralPath $_.FullName -Raw | ConvertFrom-Json })
    }

    # Each job's result and time from the jobs API (actions: read).
    $jobs = @()
    if ($env:GH_TOKEN -and $env:GITHUB_REPOSITORY -and $env:GITHUB_RUN_ID) {
        $attempt = if ($env:GITHUB_RUN_ATTEMPT) { $env:GITHUB_RUN_ATTEMPT } else { '1' }
        $json = & gh api "repos/$($env:GITHUB_REPOSITORY)/actions/runs/$($env:GITHUB_RUN_ID)/attempts/$attempt/jobs?per_page=100" 2>&1 | Out-String
        if ($LASTEXITCODE -eq 0) {
            $jobs = @(($json | ConvertFrom-Json).jobs | Where-Object { $_.name -ne 'Summary' })
        } else {
            Write-Host "::warning::GitHub's jobs API gave no answer; the times come from the result files. $json"
        }
    }

    $lines.Add('## Sound runs')
    $lines.Add('')
    $commit = ($results | Where-Object { $_.Commit } | Select-Object -First 1).Commit
    $configuration = ($results | Select-Object -First 1).Configuration
    if ($commit) { $lines.Add("Commit $commit, $configuration build.") ; $lines.Add('') }

    $lines.Add('### Jobs')
    $lines.Add('')
    if ($jobs.Count -gt 0) {
        $starts = @(); $ends = @(); $sum = 0.0
        foreach ($job in $jobs) {
            $state = if ($job.conclusion) { $job.conclusion } else { $job.status }
            $time = ''
            if ($job.started_at -and $job.completed_at) {
                $start = [datetime]$job.started_at; $end = [datetime]$job.completed_at
                $seconds = ($end - $start).TotalSeconds
                $sum += $seconds; $starts += $start; $ends += $end
                $time = ', ' + (& $formatSeconds $seconds)
            }
            $lines.Add("- $($job.name): $state$time")
        }
        if ($starts.Count -gt 0) {
            $wall = (($ends | Sort-Object | Select-Object -Last 1) - ($starts | Sort-Object | Select-Object -First 1)).TotalSeconds
            $lines.Add('')
            $lines.Add("$($jobs.Count) jobs; from the first start to the last end $(& $formatSeconds $wall); $(& $formatSeconds $sum) of runner time in all.")
        }
    } else {
        foreach ($r in $results | Sort-Object Run, Shard) {
            $lines.Add("- $($r.Run) $($r.Shard) of $($r.Shards): $(if ($r.Passed) { 'passed' } else { 'failed' }), $(& $formatSeconds $r.Seconds)")
        }
    }

    if ($BuildResult -and $BuildResult -ne 'success') { $problems.Add("the build job: $BuildResult") }
    if ($RunResult -and $RunResult -ne 'success') { $problems.Add("the test jobs: $RunResult") }

    # Every shard of every run reported, and passed.
    foreach ($run in $script:CoolSynthSoundRuns) {
        $mine = @($results | Where-Object { $_.Run -eq $run })
        if ($mine.Count -eq 0) {
            $problems.Add("no result from the $run run")
            continue
        }
        $shards = ($mine | Measure-Object -Property Shards -Maximum).Maximum
        foreach ($k in 1..$shards) {
            $one = $mine | Where-Object { $_.Shard -eq $k } | Select-Object -First 1
            if (-not $one) {
                $problems.Add("$run $k of $shards`: no result (the job ended before writing it)")
            } elseif (-not $one.Passed) {
                $problems.Add("$run $k of $shards`: $(@($one.Problems) -join '; ')")
            }
        }
    }

    # The shards of the bank add up to the whole bank.
    $lines.Add('')
    $lines.Add('### Checks across the shards')
    $lines.Add('')
    foreach ($run in @('click', 'determinism', 'levelling')) {
        $sounds = @($results | Where-Object { $_.Run -eq $run -and $_.Sound })
        if ($sounds.Count -eq 0) { continue }
        $taken = ($sounds | ForEach-Object { $_.Sound.Taken } | Measure-Object -Sum).Sum
        $totals = @($sounds | ForEach-Object { $_.Sound.Total } | Sort-Object -Unique)
        $line = "- $run`: $taken of $($totals -join ' or ') sounds over $($sounds.Count) shards"
        $lines.Add($line)
        if ($totals.Count -ne 1 -or $taken -ne $totals[0]) { $problems.Add("$run took $taken sounds over its shards, the bank has $($totals -join ' or ')") }
    }

    # Every group of the app's test program ran in some job.
    $programRuns = @($results | Where-Object { $_.Run -in @('app', 'determinism', 'click', 'timing') -and $null -ne $_.GroupsTotal })
    if ($programRuns.Count -gt 0) {
        $union = @($programRuns | ForEach-Object { @($_.Chosen) } | Sort-Object -Unique)
        $groupTotals = @($programRuns | ForEach-Object { $_.GroupsTotal } | Sort-Object -Unique)
        $lines.Add("- the app's test program: $($union.Count) of $($groupTotals -join ' or ') groups chosen over its jobs")
        if ($groupTotals.Count -ne 1 -or $union.Count -ne $groupTotals[0]) {
            $problems.Add("the app's test program has $($groupTotals -join ' or ') groups, its jobs chose $($union.Count)")
        }
    }

    # What the runs said beyond pass and fail: a retry, the levelling's changes.
    foreach ($r in $results | Where-Object { @($_.Notes).Count -gt 0 } | Sort-Object Run, Shard) {
        foreach ($note in @($r.Notes)) { $lines.Add("- $($r.Run) $($r.Shard) of $($r.Shards): $note") }
    }

    $lines.Add('')
    if ($problems.Count -gt 0) {
        $lines.Add("### Failed")
        $lines.Add('')
        foreach ($problem in $problems) { $lines.Add("- $problem") }
    } else {
        $lines.Add('### Passed: every run, every shard, the whole bank and every group.')
    }

    $text = $lines -join "`n"
    Write-Host $text
    if ($env:GITHUB_STEP_SUMMARY) {
        $text | Out-File -FilePath $env:GITHUB_STEP_SUMMARY -Append -Encoding utf8
    }
    if ($problems.Count -gt 0) {
        foreach ($problem in $problems) { Write-Host "::error::$problem" }
        throw "The sound runs failed: $($problems.Count) problems."
    }
}
