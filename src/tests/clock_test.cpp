#include "../clock_layout.h"
#include <cassert>
#include <iostream>
#include <fstream>
int main(){using namespace neutron_clock;
 assert(days(2000,2)==29&&days(2100,2)==28&&days(2024,2)==29);assert(weekday(2026,11,22)==0);assert(isoWeek(2021,1,1)==53&&isoWeek(2021,1,4)==1&&isoWeek(2018,12,31)==1);
 Snapshot t;t.uptime=456789;t.memory=42;t.cpu=54;t.gpu=46;
 for(int design=0;design<4;design++)for(bool seconds:{false,true})for(bool sensors:{false,true})for(int m=1;m<=12;m++){
 t.month=m;t.day=days(t.year,m);Config c;c.design=design;c.seconds=seconds;c.sensors=sensors;auto scene=layout(t,c);assert(!scene.empty());
 for(auto& i:scene){assert(std::isfinite(i.x)&&std::isfinite(i.y));if(i.type==0||i.type==2){assert(i.x>=0&&i.y>=0&&i.x+i.w<=462&&i.y+i.h<=1920);}else{assert(i.x>=0&&i.x<=462&&i.w>=0&&i.w<=462&&i.y>=0&&i.y<=1920&&i.h>=0&&i.h<=1920);}}
 }
 t.month=11;t.day=22;
 for(int d=0;d<4;d++){Config c;c.design=d;c.seconds=true;c.sensors=true;std::ofstream f("clock-scene-"+std::to_string(d)+".tsv");for(auto&i:layout(t,c)){f<<i.type<<'\t'<<i.x<<'\t'<<i.y<<'\t'<<i.w<<'\t'<<i.h<<'\t'<<i.size<<'\t'<<i.color<<'\t';for(auto ch:i.text){if(ch<128)f<<char(ch);else if(ch==0x00b0)f<<"deg";else if(ch==0x2022)f<<"/";else f<<"-";}f<<'\n';}}
 std::cout<<"Calendar leap years, ISO week boundaries, and all four scene bounds passed\n";
}
