@echo off

set BANKDATA=-b 3 -x0 -m target\zorkiiisector*.bin $2000 -m ..\ZorkIIIRedux\bin\*.* $2000 -w
..\C64\bin\MakeCart.exe -i target\_f_index1.a -tg -n -a $8000 %BANKDATA%	> target\t.txt

del /q target\ZorkIIIMainPatched.prg
..\c64\acme.exe -v9 -f plain --lib ..\c64\ "ZorkIIIPatcher.a"
if not exist target\ZorkIIIMainPatched.prg goto error

..\c64\bin\LZMPi.exe -pp $37 -c64mu target\ZorkIIIMainPatched.prg target\ZorkIIIMainPatched.prg $800
if not exist target\ZorkIIIMainPatched.prg goto error

del /q target\ZorkIIICartBoot.bin
..\c64\acme.exe -v9 -f plain -o target\ZorkIIICartBoot.bin --lib ..\c64\ "ZorkIIICartBoot.a"
if not exist target\ZorkIIICartBoot.bin goto error

..\C64\bin\MakeCart.exe -i target\_f_index1.a -tg -n -a $8000 -b 0 -r target\ZorkIIICartBoot.bin -c 0 0 $2000 -w -b 1 -r target\ZorkIIIMainPatched.prg -c 0 2 $2002 -w -b 2 -c 0 $2002 $4002 -w %BANKDATA% -o ZorkIII.crt
goto end

:error
echo ERROR!
:end
