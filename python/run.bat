@echo off
chcp 65001 >nul
title WordStrike
cd /d "%~dp0"
where python >nul 2>nul
if errorlevel 1 (
  echo [WordStrike] 没有找到 Python，请先安装：https://www.python.org/downloads/
  echo 安装时务必勾选 "Add python.exe to PATH"
  pause
  exit /b 1
)
python -c "import pygame, numpy" >nul 2>nul
if errorlevel 1 (
  echo [WordStrike] 第一次运行，正在安装依赖 pygame / numpy ...
  python -m pip install -r requirements.txt -i https://pypi.tuna.tsinghua.edu.cn/simple
)
python main.py
if errorlevel 1 pause
