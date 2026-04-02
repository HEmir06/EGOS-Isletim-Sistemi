@echo off
title EGOS Hata Ayiklama
echo Uygulama baslatiliyor, lütfen bekleyin...
cd /d "%~dp0Uygulama"
:: Start kullanmayalım ki bir hata varsa konsolda kalsın
EGOS.exe
pause
