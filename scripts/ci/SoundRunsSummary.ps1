param(
    [Parameter(Mandatory)][string]$LogsDirectory,
    [string]$BuildResult = '',
    [string]$RunResult = ''
)

# The last job of GitHub's "Sound runs": the job summary, the checks across the shards, and the verdict. The work is in
# Common.ps1 (Write-CoolSynthSoundRunsSummary).

. "$PSScriptRoot/Common.ps1"

Write-CoolSynthSoundRunsSummary -LogsDirectory $LogsDirectory -BuildResult $BuildResult -RunResult $RunResult
