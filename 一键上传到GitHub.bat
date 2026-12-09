@echo off
chcp 936 >nul
setlocal enabledelayedexpansion
cd /d "%~dp0"
title 一键上传到 GitHub

echo ==================================================
echo    一键上传 Demo_Code 到 GitHub
echo    目录：%CD%
echo ==================================================
echo.

where git >nul 2>nul
if errorlevel 1 (
    echo [错误] 没找到 git 命令，请先安装 Git for Windows。
    goto :end
)

git rev-parse --git-dir >nul 2>nul
if errorlevel 1 (
    echo [错误] 当前目录不是 git 仓库。
    goto :end
)

git remote get-url origin >nul 2>nul
if errorlevel 1 (
    echo [错误] 没有配置名为 origin 的远端仓库。
    goto :end
)

for /f "delims=" %%b in ('git rev-parse --abbrev-ref HEAD') do set "BR=%%b"

echo [1/3] 扫描并暂存所有改动 ...
git add -A
if errorlevel 1 goto :fail

git diff --cached --quiet
if errorlevel 1 (
    set "MSG=%~1"
    if "!MSG!"=="" (
        for /f "delims=" %%i in ('powershell -NoProfile -Command "Get-Date -Format 'yyyy-MM-dd HH:mm'"') do set "TS=%%i"
        set "MSG=更新 !TS!"
    )
    echo [2/3] 提交：!MSG!
    git commit -m "!MSG!"
    if errorlevel 1 goto :fail
) else (
    echo [2/3] 没有新改动，跳过提交。
)

echo [3/3] 推送到 GitHub（分支：!BR!）...
git push -u origin "!BR!" 2>nul
if not errorlevel 1 goto :ok

echo.
echo    直连失败，改用备用 IP 重试 ...
for %%I in (20.27.177.113 140.82.112.3 20.200.245.247) do (
    echo    - 尝试 %%I ...
    git -c http.curloptResolve=github.com:443:%%I push -u origin "!BR!"
    if not errorlevel 1 goto :ok
)
goto :fail

:ok
echo.
echo [完成] 已同步到 GitHub。
git -c core.quotepath=false --no-pager log --oneline -1
echo.
git --no-pager status -sb
goto :end

:fail
echo.
echo [失败] 上传没有完成，请把上面的错误信息发给我。
goto :end

:end
echo.
pause
endlocal