@echo off
rem Double-click this to install the cygwin1.dll in this directory. If your Cygwin
rem isn't found, name its directory, e.g.: install.cmd D:\cygwin64
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -Root "%~1"
