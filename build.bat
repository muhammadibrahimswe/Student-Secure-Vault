@echo off
echo Building Secure Student Vault Backend...
g++ -std=c++17 -Wall -Wextra -Iinclude -DSODIUM_STATIC ^
  src\main.cpp ^
  src\CryptoManager.cpp ^
  src\FileTypeManager.cpp ^
  src\FilePreviewService.cpp ^
  src\FileProcessor.cpp ^
  src\User.cpp ^
  src\VaultFile.cpp ^
  src\MetadataManager.cpp ^
  src\CategoryManager.cpp ^
  src\AuthenticationManager.cpp ^
  src\StatisticsManager.cpp ^
  src\Vault.cpp ^
  src\SecureStudentVault.cpp ^
  src\WebServer.cpp ^
  -Wl,-Bstatic -lsodium -lz -Wl,-Bdynamic -lws2_32 ^
  -o ssv.exe

if %errorlevel% neq 0 (
    echo Build failed!
    exit /b %errorlevel%
)
echo Build succeeded: ssv.exe
