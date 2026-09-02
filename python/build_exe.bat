@echo off
chcp 65001 >nul
title 打包 WordStrike.exe
cd /d "%~dp0"
echo [1/3] 安装打包工具 PyInstaller ...
python -m pip install pyinstaller -r requirements.txt -i https://pypi.tuna.tsinghua.edu.cn/simple
echo [2/3] 打包中（约 1-3 分钟）...
python -m PyInstaller --noconfirm --clean --onefile --windowed --name WordStrike main.py
if errorlevel 1 (
  echo 打包失败，请把上面的报错发给我。
  pause
  exit /b 1
)
echo [3/3] 复制词库文件夹 ...
xcopy /E /I /Y words dist\words >nul
echo.
echo 完成！可分发的文件在 dist 文件夹：WordStrike.exe + words 文件夹（两者放在一起）。
echo 把整个 dist 文件夹压缩成 zip 发给别人即可，对方不需要安装 Python。
pause
