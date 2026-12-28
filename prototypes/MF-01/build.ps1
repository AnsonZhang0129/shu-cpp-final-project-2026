$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$src = '../../src'
$utf8 = New-Object System.Text.UTF8Encoding($false)
$html = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'screen.html'))
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'screen.inc'), ('const char screenHtml[]=R"MF01(' + $html + ')MF01";'), $utf8)
g++ -std=c++11 -finput-charset=UTF-8 -fexec-charset=UTF-8 -Wall -Wextra -Wpedantic -O1 -static -I $src panel.cpp local.cpp "$src/menu.cpp" "$src/book_session.cpp" "$src/storage.cpp" "$src/ledger.cpp" "$src/crud.cpp" "$src/validation.cpp" "$src/ui.cpp" "$src/query_sort.cpp" "$src/stats_feature.cpp" -lws2_32 -ladvapi32 -lshell32 -lcomdlg32 -o MF-01.exe
if ($LASTEXITCODE -ne 0) {throw 'Build failed'}
[Console]::OutputEncoding = $utf8
$preview = & .\MF-01.exe --preview
if ($LASTEXITCODE -ne 0) {throw 'Preview failed'}
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'preview.html'),($preview -join [Environment]::NewLine),$utf8)
