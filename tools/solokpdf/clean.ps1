[CmdletBinding(PositionalBinding = $false)]
param([switch]$Apply)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).ProviderPath
$top = git -C $root rev-parse --show-toplevel
if ($LASTEXITCODE -ne 0 -or $top.Replace('/', '\') -ne $root) {
    throw "Expected a Git checkout at $root"
}

$targets = @(
    '.work/tests-tmp'
    foreach ($config in 'dbg64', 'dbg64_asan') {
        foreach ($name in 'obj', 'obj-s', 'embedded', 'embedded-static', 'embedded.lzsa', 'embedded-static.lzsa') {
            "out/$config/$name"
        }
    }
)

function Get-CleanupFiles($item) {
    if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint -or $item.Name -eq '.git') {
        throw "Unsafe entry $($item.FullName)"
    }
    if (!$item.PSIsContainer) {
        return $item
    }
    foreach ($child in Get-ChildItem -LiteralPath $item.FullName -Force) {
        Get-CleanupFiles $child
    }
}

# Validate every target before removing anything, including links in parent paths.
$tracked = git -C $root ls-files -- $targets
if ($LASTEXITCODE -ne 0 -or $tracked) {
    throw "Cannot confirm targets are untracked. $tracked"
}
$ignored = @(git -C $root check-ignore -- $targets)
if ($LASTEXITCODE -ne 0 -or $ignored.Count -ne $targets.Count) {
    throw 'Cleanup paths must be ignored by Git.'
}
$paths = foreach ($target in $targets) {
    $path = Join-Path $root $target
    if (!(Test-Path -LiteralPath $path)) { continue }
    $parent = $root
    foreach ($part in $target.Split('/')) {
        $parent = Join-Path $parent $part
        $item = Get-Item -LiteralPath $parent -Force
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw "Refusing to follow $parent"
        }
    }
    $resolved = (Resolve-Path -LiteralPath $path).ProviderPath
    if ($resolved -ne $path -or $item.PSIsContainer -eq $target.EndsWith('.lzsa')) {
        throw "Unexpected cleanup target $resolved"
    }
    $stats = Get-CleanupFiles $item | Measure-Object -Property Length -Sum
    Write-Host ('{0}  {1} files  {2:N1} MiB' -f $target, $stats.Count, ($stats.Sum / 1MB))
    $resolved
}

if (!$paths) {
    Write-Host 'Nothing to clean.'
    return
}
if (!$Apply) {
    Write-Host 'Preview only. Run again with -Apply to remove these paths.'
    return
}
foreach ($path in $paths) {
    Remove-Item -LiteralPath $path -Recurse -Force
}
