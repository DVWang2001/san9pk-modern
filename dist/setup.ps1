# Installs / removes the patch. -Game: folder of San9WPK.exe, otherwise it is looked up.
param([string]$Game, [switch]$Remove)
$ErrorActionPreference = 'Stop'
try { [Console]::OutputEncoding = [Text.Encoding]::UTF8 } catch {}
function Fail($m) { Write-Host "[失敗] $m" -ForegroundColor Red; exit 1 }
function Done($m) { Write-Host "[完成] $m" -ForegroundColor Green; exit 0 }
$verify = '請在 Steam 對遊戲按右鍵，選「內容」→「已安裝的檔案」→「驗證遊戲檔案的完整性」'

if (-not $Game) {
    $here = Split-Path $PSScriptRoot
    $try = @($here, (Split-Path $here))
    foreach ($r in 'SOFTWARE', 'SOFTWARE\WOW6432Node') {
        $k = Get-ItemProperty "HKLM:\$r\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 628050" -ErrorAction SilentlyContinue
        if ($k) { $try += $k.InstallLocation }
    }
    $Game = $try | Where-Object { $_ -and (Test-Path -LiteralPath (Join-Path $_ 'San9WPK.exe')) } | Select-Object -First 1
    if (-not $Game) { $Game = (Read-Host '找不到遊戲。請貼上 San9WPK.exe 所在資料夾的完整路徑').Trim().Trim('"') }
}
if (-not $Game -or -not (Test-Path -LiteralPath (Join-Path $Game 'San9WPK.exe'))) { Fail '這個資料夾裡沒有 San9WPK.exe。沒有更動任何檔案。' }
Write-Host "遊戲位置：$Game"
$exe = Join-Path $Game 'San9WPK.exe'; $dll = Join-Path $Game 'MyDoc.dll'; $orig = Join-Path $Game 'MyDoc_orig.dll'; $new = Join-Path $PSScriptRoot 'MyDoc.dll'
if (Get-Process San9WPK -ErrorAction SilentlyContinue) { Fail '遊戲正在執行，請先關閉遊戲再試。沒有更動任何檔案。' }
# our own DLL names MyDoc_orig; the game's file does not
$ours = (Test-Path -LiteralPath $dll) -and [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dll)).Contains('MyDoc_orig.')

try {
    if ($Remove) {
        if (-not $ours -and (Test-Path -LiteralPath $dll)) { Write-Host '目前沒有安裝補丁，不需要移除。'; exit 0 }
        if (-not (Test-Path -LiteralPath $orig)) { Fail "找不到備份檔 MyDoc_orig.dll。$verify。" }
        Move-Item -LiteralPath $orig $dll -Force
        Done '補丁已移除，遊戲恢復原狀。'
    }
    if (-not (Test-Path -LiteralPath $new)) { Fail '找不到 patch\MyDoc.dll。請重新解壓縮整個 zip。' }
    $v = (Get-Item -LiteralPath $exe).VersionInfo.FileVersion
    if ($v -ne '1.2.0.0') { Fail "這個補丁只支援 Steam 版 San9WPK.exe 1.2.0.0，你的是 $v。沒有更動任何檔案。" }
    if ($ours) { if (-not (Test-Path -LiteralPath $orig)) { Fail "找不到遊戲原本的 MyDoc.dll。$verify，再重新安裝。" } }
    elseif (Test-Path -LiteralPath $dll) { Copy-Item -LiteralPath $dll $orig -Force }
    else { Fail "找不到遊戲原本的 MyDoc.dll。$verify，再重新安裝。" }
    Copy-Item -LiteralPath $new $dll -Force
} catch { Fail "無法寫入遊戲資料夾：$($_.Exception.Message)" }
Write-Host 'F10 加快、F9 減慢。要移除時執行 uninstall.bat。'
Done '補丁已安裝。從 Steam 開啟遊戲就會生效。'
