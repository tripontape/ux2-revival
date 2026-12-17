#pragma once
#define UX2_EXCHANGE CTL_CODE(0x8331,0x811,METHOD_BUFFERED,FILE_READ_DATA|FILE_WRITE_DATA)
struct UxFrame { int left,right; };
struct UxPacket {
 unsigned version,count,needed,reserved;
 UxFrame frames[960];
};
static_assert(sizeof(UxPacket)==7696);

