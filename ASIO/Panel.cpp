#include "BufferSettings.hpp"
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
 auto s=ux2::load();
 return ux2::panel(nullptr,s,false)==-1?1:0;
}
