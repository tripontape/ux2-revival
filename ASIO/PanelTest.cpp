#include "BufferSettings.hpp"
#include <commctrl.h>
#include <cstdio>
#include <initializer_list>
static int checks=0;
static void CALLBACK telemetry(HWND,UINT,UINT_PTR timer,DWORD){
 auto w=GetActiveWindow();
 KillTimer(nullptr,timer);
 if(!w||!GetDlgItem(w,400))return;
 for(int i=0;i<14;i++){
   int id=400+i*5;
   if(SendDlgItemMessageW(w,id+1,CB_GETCOUNT,0,0)==16&&SendDlgItemMessageW(w,id+2,CB_GETCOUNT,0,0)==120&&SendDlgItemMessageW(w,id+3,CB_GETCOUNT,0,0)==128&&SendDlgItemMessageW(w,id+4,CB_GETCOUNT,0,0)==128)checks++;
 }
 SendMessageW(w,WM_COMMAND,IDCANCEL,0);
}
static void CALLBACK inspect(HWND,UINT,UINT_PTR timer,DWORD){
 auto w=GetActiveWindow();
 if(!w||!GetDlgItem(w,102))return;
 KillTimer(nullptr,timer);
 auto tab=GetDlgItem(w,102);
 checks+=SendDlgItemMessageW(w,162,CB_GETCOUNT,0,0)==5;
 checks+=SendDlgItemMessageW(w,164,CB_GETCOUNT,0,0)==16;
 checks+=SendDlgItemMessageW(w,166,CB_GETCOUNT,0,0)==2;
 for(int id:{185,189})checks+=SendDlgItemMessageW(w,id,CB_GETCOUNT,0,0)==6;
 checks+=TabCtrl_GetItemCount(tab)==5;
 checks+=SendDlgItemMessageW(w,116,CB_GETCOUNT,0,0)==6;
 checks+=SendDlgItemMessageW(w,131,CB_GETCOUNT,0,0)==10;
 checks+=SendDlgItemMessageW(w,133,CB_GETCOUNT,0,0)==5;
 for(int i=0;i<5;i++){
  TabCtrl_SetCurSel(tab,i);NMHDR h{tab,102,TCN_SELCHANGE};
  SendMessageW(w,WM_NOTIFY,102,(LPARAM)&h);
  bool ok=true;
  for(int j=0;j<5;j++){
   HWND child=GetDlgItem(w,j==0?116:j==1?131:j==2?140:j==3?171:222);
   ok&=child&&bool(GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE)==(i==j);
  }
  printf("tab %d %d\n",i,ok);checks+=ok;
 }
 SendDlgItemMessageW(w,175,CB_SETCURSEL,1,0);SendMessageW(w,WM_COMMAND,MAKEWPARAM(175,CBN_SELCHANGE),0);
 checks+=SendDlgItemMessageW(w,162,CB_GETCURSEL,0,0)==4;
 SendDlgItemMessageW(w,162,CB_SETCURSEL,0,0);SendMessageW(w,WM_COMMAND,MAKEWPARAM(162,CBN_SELCHANGE),0);
 checks+=SendDlgItemMessageW(w,175,CB_GETCURSEL,0,0)==0;
 for(int i:{185,189}){
  auto choose=[&](int n){SendDlgItemMessageW(w,i,CB_SETCURSEL,n,0);SendMessageW(w,WM_COMMAND,MAKEWPARAM(i,CBN_SELCHANGE),0);};
  choose(1);checks+=SendDlgItemMessageW(w,i+2,CB_GETCOUNT,0,0)==98;
  SendDlgItemMessageW(w,i+2,CB_SETCURSEL,31,0);
  choose(3);checks+=SendDlgItemMessageW(w,i+2,CB_GETCOUNT,0,0)==127;
  choose(0);checks+=SendDlgItemMessageW(w,i+2,CB_GETCURSEL,0,0)==31;
 }
 SetTimer(nullptr,0,300,telemetry);
 SendMessageW(w,WM_COMMAND,155,0);
 SendMessageW(w,WM_COMMAND,IDCANCEL,0);
}
int wmain(){
 auto s=ux2::load();auto old=s;SetTimer(nullptr,0,100,inspect);
 auto ret=ux2::panel(nullptr,s,false);
 printf("panel %d/36, cancel %lld\n",checks,(long long)ret);
 return checks==36&&ret==IDCANCEL&&s==old?0:1;
}
