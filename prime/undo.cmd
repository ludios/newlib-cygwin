@echo off
rem Double-click this to put back the cygwin1.dll that install.cmd replaced last.
rem If your Cygwin isn't found, name its directory, e.g.: undo.cmd D:\cygwin64
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -Undo -Root "%~1"
