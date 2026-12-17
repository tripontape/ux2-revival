# UX2 WaveRT / WDM

Экспериментальный виртуальный аудиоадаптер ROOT\UX2Wdm для Windows x64. Пользовательский процесс UX2Audio связывает его с физической картой через WinUSB. Этот код не входит в установщик 0.7.0. Подписи Microsoft нет, загрузка в ядро не проверялась. До выпуска требуется проверить изоляцию доступа к управляющему каналу, многопользовательские сеансы и работу со штатной защитой Windows.

Исходники перенесены из ветки разработки 0.7.0 Preview 5. Основа — [Microsoft Windows Driver Samples](https://github.com/microsoft/Windows-driver-samples/tree/d34bc095c8e5785a1c534a79df6630ec06ebf36f/audio/simpleaudiosample/Source). Лицензия [MS-PL](LICENSE).

## Сборка

В каталоге kits в корне репозитория распакуйте Microsoft.Windows.WDK.x64 10.0.26100.7584 в microsoft.windows.wdk.x64, а Microsoft.Windows.SDK.CPP 10.0.26100.9457 в microsoft.windows.sdk.cpp. Для сборки нужен LLVM-MinGW с clang-21, ld.lld и windres. Запустите из корня проекта в PowerShell 7, задав в $cc полный путь к x86_64-w64-mingw32-clang++.exe.

    .\WDM\Build.ps1 -Compiler $cc

Сценарий собирает SYS, проверяет INF и создаёт каталог, без установки и подписи. Заголовки Queue.h и Wire.h нужны также при сборке пользовательской части и тестов.
