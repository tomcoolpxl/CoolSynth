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
    param(
        [Parameter(Mandatory)][pscustomobject]$BuildContext
    )

    $logPath = Join-Path $BuildContext.LogsDirectory 'build.log'
    Invoke-LoggedCommand -LogPath $logPath -ScriptBlock {
        Push-Location $BuildContext.SourceRoot
        try {
            & cmake --build --preset $BuildContext.BuildPreset --config $BuildContext.Configuration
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
        [Parameter(Mandatory)][string]$LogPath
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

    $standaloneZip = Join-Path $BuildContext.PackageDirectory "$($BuildContext.ProjectName)-windows-x64-standalone-$($BuildContext.TagName).zip"
    $vst3Zip = Join-Path $BuildContext.PackageDirectory "$($BuildContext.ProjectName)-windows-x64-vst3-$($BuildContext.TagName).zip"

    $standalonePayload = @(Get-ChildItem -LiteralPath $standaloneStage -Force | Select-Object -ExpandProperty FullName)
    if ($standalonePayload.Count -eq 0) {
        throw "Standalone package staging directory is empty: $standaloneStage"
    }

    Compress-Archive -Path $standalonePayload -DestinationPath $standaloneZip -CompressionLevel Optimal -Force
    Compress-Archive -Path (Join-Path $vst3Stage "$($BuildContext.ProjectName).vst3") -DestinationPath $vst3Zip -CompressionLevel Optimal -Force

    # The CLAP is one file (D216).
    $clapZip = Join-Path $BuildContext.PackageDirectory "$($BuildContext.ProjectName)-windows-x64-clap-$($BuildContext.TagName).zip"
    Compress-Archive -Path $ArtifactPaths.ClapFile -DestinationPath $clapZip -CompressionLevel Optimal -Force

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
    $buildDir = Join-Path $BuildContext.BuildDirectory "$($BuildContext.ProjectName)_artefacts/$($BuildContext.Configuration)"
    $baseName = "$($BuildContext.ProjectName)-Setup-$($BuildContext.TagName)"
    $script = Join-Path $BuildContext.SourceRoot 'installer/CoolSynth.iss'

    $packageDir = $BuildContext.PackageDirectory
    # ISCC's lines go to the screen and the log, not into this function's result (which must be the one package).
    Invoke-LoggedCommand -LogPath (Join-Path $BuildContext.LogsDirectory 'installer.log') -ScriptBlock {
        & $iscc "/DAppVersion=$version" "/DBuildDir=$buildDir" "/O$packageDir" "/F$baseName" $script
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
