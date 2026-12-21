param(
    [Parameter(Mandatory)][ValidateSet('build', 'engine', 'levelling', 'click', 'determinism', 'app', 'timing')][string]$Run,
    [Parameter(Mandatory)][ValidateSet('Debug', 'Release')][string]$Configuration,
    [int]$Shard = 1,
    [int]$Shards = 1,
    [int]$TimeoutMinutes = 60
)

# GitHub's "Sound runs" (.github/workflows/sound-runs.yml, docs/design/interface-packages/WP20-sound-runs-on-github.md):
# the build job's step, or one shard of one run. The work is in Common.ps1.

. "$PSScriptRoot/Common.ps1"

$sourceRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
$context = New-CoolSynthBuildContext -SourceRoot $sourceRoot -Configuration $Configuration

Write-Host "Runner image: $($context.RunnerImage)"
Write-Host "Configuration: $($context.Configuration)"
Write-Host "Run: $Run, shard $Shard of $Shards, job limit $TimeoutMinutes min"

if ($Run -eq 'build') {
    New-Item -ItemType Directory -Path $context.LogsDirectory -Force | Out-Null
    Invoke-CoolSynthBootstrap -SourceRoot $context.SourceRoot
    Invoke-CoolSynthConfigure -BuildContext $context
    # Only what the runs call: the engine's and the app's test programs, the VST3 and the CLAP the app's program hosts
    # ("Hosted VST3", "Hosted CLAP"), and the levelling tool. Not the app or the renderer, which no run uses.
    Invoke-CoolSynthBuild -BuildContext $context -Targets @('CoolSynthEngineTests', 'CoolSynthMidiLearnTests', 'CoolSynth_VST3', 'CoolSynth_CLAP', 'CoolSynthPresetNormalizer')
    New-CoolSynthSoundRunsBundle -BuildContext $context
}
else {
    Invoke-CoolSynthSoundRun -BuildContext $context -Run $Run -Shard $Shard -Shards $Shards -TimeoutMinutes $TimeoutMinutes
}
