#pragma once
NTSTATUS UxStart(PDRIVER_OBJECT driver);
void UxStop();
void UxRender(const BYTE*,ULONG);
void UxCapture(BYTE*,ULONG);
void UxReset(bool capture);

