param([ValidateSet('Preflight', 'Measure', 'Cleanup')][string]$Phase = 'Measure')

$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:GITHUB_EVENT_NAME -ne 'workflow_dispatch' -or
    $env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:RUNNER_OS -ne 'Windows') {
    throw 'Use the manually dispatched GitHub-hosted Windows workflow'
}

$prefix = "SolokPDF-Chat-${env:GITHUB_RUN_ID}-${env:GITHUB_RUN_ATTEMPT}-"

function Clear-Guard([string]$Scope) {
    $filter = "$Scope*"
    Get-NetFirewallRule -PolicyStore PersistentStore |
        Where-Object Name -like $filter |
        Remove-NetFirewallRule -ErrorAction Continue
    foreach ($store in @('PersistentStore', 'ActiveStore')) {
        $remaining = @(Get-NetFirewallRule -PolicyStore $store | Where-Object Name -like $filter)
        if ($remaining.Count) {
            throw "Firewall rules still present in ${store}: $($remaining.Name -join ', ')"
        }
    }
    Write-Host "Verified firewall rule removal for $Scope"
}

if ($Phase -eq 'Cleanup') {
    Clear-Guard $prefix
    return
}

$runtime = foreach ($root in @(${env:ProgramFiles(x86)}, $env:ProgramFiles, $env:LOCALAPPDATA)) {
    if (!$root) { continue }
    $dir = Join-Path $root 'Microsoft\EdgeWebView\Application'
    if (Test-Path -LiteralPath $dir) {
        Get-ChildItem -LiteralPath $dir -Filter 'msedgewebview2.exe' -File -Depth 1
    }
}
$runtime = @($runtime | Sort-Object -Property FullName -Unique)
if (!$runtime.Count) { throw 'Installed WebView2 runtime executable unavailable for firewall protection' }
if ((Get-Service -Name MpsSvc).Status -ne 'Running') { throw 'Windows Firewall service is unavailable' }
$profiles = @(Get-NetFirewallProfile -PolicyStore ActiveStore)
if (!$profiles.Count -or ($profiles | Where-Object Enabled -ne 'True')) {
    throw 'Windows Firewall must be active on all profiles for the host comparison'
}

$scope = "$prefix$Phase-"
function Block-Program([string]$Rule, [string]$Program, [string[]]$Address) {
    $name = "$scope$Rule"
    Write-Host "Installing outbound block $name for $Program ($($Address -join ', '))"
    New-NetFirewallRule -PolicyStore PersistentStore -Name $name -DisplayName $name `
        -Direction Outbound -Action Block -Profile Any -Program $Program -RemoteAddress $Address | Out-Null
    $active = Get-NetFirewallRule -Name $name -PolicyStore ActiveStore
    $application = $active | Get-NetFirewallApplicationFilter
    $addressFilter = $active | Get-NetFirewallAddressFilter
    if ($active.Enabled -ne 'True' -or $active.Action -ne 'Block' -or $active.Direction -ne 'Outbound' -or
        $active.Profile -ne 'Any' -or $application.Program -ne $Program -or
        (Compare-Object $Address @($addressFilter.RemoteAddress))) {
        throw "Unexpected active firewall rule $name, program=$($application.Program), remote=$($addressFilter.RemoteAddress -join ', ')"
    }
    Write-Host "Verified active rule $name"
}

$target = if ($Phase -eq 'Preflight') {
    Get-Item -LiteralPath (Join-Path $env:SystemRoot 'System32\where.exe')
} else {
    Get-Item -LiteralPath $env:SUMATRA_TEST_EXE
}

$runError = $null
$measureExit = 0
try {
    for ($i = 0; $i -lt $runtime.Count; $i++) {
        Block-Program "WebView2-$i" $runtime[$i].FullName @('Any')
    }
    # Keep 127/8 available for the fixture API. IPv6 range endpoints exclude unspecified and loopback.
    Block-Program 'IPv4' $target.FullName @('0.0.0.1-126.255.255.255', '128.0.0.0-255.255.255.255')
    Block-Program 'IPv6' $target.FullName @('::2-ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff')
    if ($Phase -eq 'Measure') {
        $env:CHAT_PERF_OUTBOUND_GUARD = '1'
        bun experiments/pdfium/chat-performance.ts out/solok-perf/chat startup ab
        $measureExit = $LASTEXITCODE
    }
} catch {
    $runError = $_
    throw
} finally {
    Remove-Item Env:CHAT_PERF_OUTBOUND_GUARD -ErrorAction SilentlyContinue
    try {
        Clear-Guard $scope
    } catch {
        if (!$runError) { throw }
        Write-Warning "Firewall cleanup failed: $_"
    }
}
exit $measureExit
