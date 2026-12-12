$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:GITHUB_EVENT_NAME -ne 'workflow_dispatch' -or
    $env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:RUNNER_OS -ne 'Windows') {
    throw 'Use the manually dispatched GitHub-hosted Windows workflow'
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
if (Get-NetFirewallProfile -PolicyStore ActiveStore | Where-Object Enabled -ne True) {
    throw 'Windows Firewall must be active on all profiles for the host comparison'
}

$rules = [System.Collections.Generic.List[string]]::new()
$prefix = "SolokPDF-Chat-${env:GITHUB_RUN_ID}-${env:GITHUB_RUN_ATTEMPT}"
function Block-Program($Program, $Address) {
    $name = "$prefix-$($rules.Count)"
    $rules.Add($name)
    New-NetFirewallRule -Name $name -DisplayName $name -Direction Outbound -Action Block -Profile Any `
        -Program $Program -RemoteAddress $Address | Out-Null
    $active = Get-NetFirewallRule -Name $name -PolicyStore ActiveStore
    if ($active.Enabled -ne 'True' -or $active.Action -ne 'Block') {
        throw "Firewall rule failed to activate for $Program"
    }
    Write-Host "Blocked outbound $Program ($($Address -join ', '))"
}

try {
    foreach ($exe in $runtime) { Block-Program $exe.FullName @('Any') }
    # The app needs IPv4 loopback for the fixture API.
    Block-Program (Get-Item -LiteralPath $env:SUMATRA_TEST_EXE).FullName @(
        '0.0.0.0-126.255.255.255', '128.0.0.0-255.255.255.255', '::/0'
    )
    $env:CHAT_PERF_OUTBOUND_GUARD = '1'
    bun experiments/pdfium/chat-performance.ts out/solok-perf/chat startup ab
    $measureExit = $LASTEXITCODE
} finally {
    Remove-Item Env:CHAT_PERF_OUTBOUND_GUARD -ErrorAction SilentlyContinue
    foreach ($name in $rules) { Remove-NetFirewallRule -Name $name -ErrorAction SilentlyContinue }
}
exit $measureExit
