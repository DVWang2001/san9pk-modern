# Coverage of patch.c by the offline tests: line and branch figures plus the lines / branches never reached.
# usage: coverage.ps1 [-List]
param([switch]$List)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$gcc = 'C:\MinGW\bin\gcc.exe'
$dx = @('-D__C89_NAMELESS=__extension__','-idirafter','C:/Strawberry/c/x86_64-w64-mingw32/include')
if (-not (Test-Path cov)) { New-Item -ItemType Directory cov | Out-Null }
Remove-Item cov\* -ErrorAction SilentlyContinue
& $gcc -c -O0 -DCOVERAGE --coverage $dx[0] -o cov\tests.o tests.c $dx[1] $dx[2]
if ($LASTEXITCODE) { exit 1 }
& $gcc -shared -o cov\tests.dll cov\tests.o ..\src\mydoc.def '-Wl,--enable-stdcall-fixup' -lgcov -lgdi32 -luser32 -lwinmm -lpsapi
if ($LASTEXITCODE) { exit 1 }
Copy-Item cov\tests.dll run\MyDoc.dll -Force
& powershell -NoProfile -File "$PSScriptRoot\runhost.ps1"
& C:\MinGW\bin\gcov.exe -b -c -o cov cov\tests.o | Out-Null
Move-Item *.gcov cov\ -Force
python -X utf8 coverage.py cov/patch.c.gcov $(if ($List) { '--list' })
