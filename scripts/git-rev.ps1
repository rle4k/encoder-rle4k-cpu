#requires -Version 5.1
<#
.SYNOPSIS
  Get-GitRevision: resolve the build-time source revision (version traceability v1).

.DESCRIPTION
  Fallback chain (never throws, only degrades):
    1. -Explicit   (script parameter, e.g. CI passes it in)
    2. $env:GIT_SHA
    3. $env:GITHUB_SHA (Gitea Actions act_runner injection)
    4. git describe --tags --always --dirty  (run in -RepoRoot)
    5. 'unknown'
  A missing git environment degrades the build, it never breaks it.
  Dot-source only — not an entry point.

.EXAMPLE
  . (Join-Path $PSScriptRoot 'git-rev.ps1')
  $rev = Get-GitRevision -RepoRoot $RepoRoot
  $rev.Revision   # v0.2.1-...-71-g0a40276-dirty or 'unknown'
  $rev.Dirty     # $true when tree was dirty at build time
#>
Set-StrictMode -Version Latest

function Get-GitRevision {
    param(
        [string] $RepoRoot = (Split-Path -Parent $PSScriptRoot),
        [string] $Explicit
    )

    foreach ($cand in @($Explicit, $env:GIT_SHA, $env:GITHUB_SHA)) {
        if ($cand) {
            return [pscustomobject]@{
                Revision = [string]$cand
                Source   = 'injected'
                Dirty    = ([string]$cand -match '-dirty$')
            }
        }
    }

    if (Get-Command git.exe -ErrorAction SilentlyContinue) {
        try {
            $desc = (& git.exe -C $RepoRoot describe --tags --always --dirty 2>$null)
            if ($LASTEXITCODE -eq 0 -and $desc) {
                $desc = ([string]$desc).Trim()
                return [pscustomobject]@{
                    Revision = $desc
                    Source   = 'git-describe'
                    Dirty    = ($desc -match '-dirty$')
                }
            }
        } catch { }
    }

    return [pscustomobject]@{ Revision = 'unknown'; Source = 'fallback'; Dirty = $false }
}

function Write-BuildInfoFile {
<#
.SYNOPSIS
  Write a build-info.txt fingerprint next to a build artifact (LIB local track).
  Pure build by-product: lives under build/, is cleaned with it, never enters
  headers or binaries.
#>
    param(
        [Parameter(Mandatory)][string] $OutFile,
        [Parameter(Mandatory)][psobject] $Revision,   # from Get-GitRevision
        [string] $Config = '',
        [string] $Compiler = 'unknown'
    )
    $lines = @(
        "git_revision=$($Revision.Revision)"
        "revision_source=$($Revision.Source)"
        "dirty=$([bool]$Revision.Dirty)"
        "build_time_utc=$([DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ssZ'))"
        if ($Config)   { "config=$Config" }
        "compiler=$Compiler"
        "machine=$env:COMPUTERNAME"
    )
    $dir = Split-Path -Parent $OutFile
    if ($dir -and -not (Test-Path -LiteralPath $dir)) {
        New-Item -ItemType Directory -Force -Path $dir | Out-Null
    }
    Set-Content -LiteralPath $OutFile -Value $lines -Encoding UTF8
}

function Get-MsvcCompilerVersion {
<#
.SYNOPSIS
  Best-effort MSVC tool directory version (e.g. 14.44.35207) via vswhere.
  Returns 'unknown' without throwing.
#>
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) { return 'unknown' }
    try {
        $vsPath = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null | Select-Object -First 1)
        if (-not $vsPath) { return 'unknown' }
        $msvc = Join-Path $vsPath 'VC\Tools\MSVC'
        $ver = (Get-ChildItem -LiteralPath $msvc -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending | Select-Object -First 1).Name
        if ($ver) { return $ver }
    } catch { }
    return 'unknown'
}
