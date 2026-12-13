#include "catalog.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace world {
namespace {
bool leap(int y) { return y%4==0 && (y%100!=0 || y%400==0); }
int leapDays(int y) { --y; return y/4-y/100+y/400; }
int span(int y,int m) {
    constexpr int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return days[m-1]+(m==2 && leap(y));
}
int jan(int y) { return 365*(y-1900)+leapDays(y)-leapDays(1900); }
std::string two(int v) {return (v<10?"0":"")+std::to_string(v);}
std::uint64_t mag(Amount a) {
    return a<0?static_cast<std::uint64_t>(-(a+1))+1:static_cast<std::uint64_t>(a);
}
}
Tick at(int year,int month,int day,int hour,int minute) {
    if(year<1900 || year>2500 || month<1 || month>12 || day<1 || day>span(year,month) ||
       hour<0 || hour>23 || minute<0 || minute>=60 || minute%15)
        throw std::invalid_argument("无效经营日期或时刻");
    int days=jan(year)+day-1;
    for(int m=1;m<month;++m) days+=span(year,m);
    return days*Day+hour*4+minute/15;
}
Date date(Tick t) {
    if(t<0 || t>=jan(2501)*Day) throw std::out_of_range("经营日期超出范围");
    const int d=int(t/Day);
    int year=1900+d/365;
    while(jan(year)>d) --year;
    int day=d-jan(year),month=1;
    while(day>=span(year,month)) {day-=span(year,month);++month;}
    return {year,month,day+1,int(t%Day)/4,int(t%4)*15};
}
std::string stamp(Tick t,bool withTime) {
    const auto d=date(t);
    return std::to_string(d.year)+"-"+two(d.month)+"-"+two(d.day)+
           (withTime?" "+two(d.hour)+":"+two(d.minute):"");
}
Tick nextMonth(Tick t) {
    const auto d=date(t);
    return at(d.year+(d.month==12),d.month%12+1);
}
Tick nextClose(Tick t) {
    const Tick close=t/Day*Day+80;
    return close>t ? close : close+Day;
}
std::string number(Amount a,int places) {
    if(places<0 || places>12) throw std::invalid_argument("小数位数无效");
    std::string x=std::to_string(mag(a));
    if(int(x.size())<=places) x.insert(0,places+1-x.size(),'0');
    const int end=int(x.size())-places;
    if(places) {
        x.insert(end,".");
        while(x.back()=='0') x.pop_back();
        if(x.back()=='.') x.pop_back();
    }
    for(int i=end-3;i>0;i-=3) x.insert(i,",");
    return (a<0?"-":"")+x;
}
std::string pct(int bps) { return number(bps)+"%"; }
int bounded(int n,int low,int high) {return std::max(low,std::min(high,n));}

// Evaluate even the rare overflowing intermediate without floating point or
// compiler-specific 128-bit types. The common path only needs a multiply/divide.
Amount ratio(Amount a,Amount b,Amount divisor) {
    if(divisor<=0) throw std::invalid_argument("换算分母无效");
    if(!a || !b) return 0;
    using U=std::uint64_t;
    U x=mag(a),y=mag(b),d=U(divisor),q=0,r=0;
    const U limit=U(std::numeric_limits<Amount>::max());
    if(x<=std::numeric_limits<U>::max()/y) {
        q=x*y/d; r=x*y%d;
    } else {
        U part=x/d, rest=x%d;
        while(y) {
            if(y&1) {
                if(part>limit-q) throw std::overflow_error("金额超出范围");
                q+=part;
                r+=rest;
                if(r>=d) {r-=d;++q;}
                if(q>limit) throw std::overflow_error("金额超出范围");
            }
            y>>=1;
            if(y) {
                if(part>limit/2) throw std::overflow_error("金额超出范围");
                part*=2; rest*=2;
                if(rest>=d) {rest-=d;++part;}
            }
        }
    }
    if(q>limit || (q==limit && r*2>=d)) throw std::overflow_error("金额超出范围");
    if(r*2>=d) ++q;
    return (a<0)!=(b<0)?-Amount(q):Amount(q);
}
std::uint32_t mix(std::uint32_t seed,std::uint32_t a,std::uint32_t b) {
    std::uint32_t n=seed^(a*0x9e3779b9u)^(b*0x85ebca6bu);
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return n^(n>>16);
}
bool readable(const std::string& text,std::size_t bytes) {
    if(text.size()>bytes) return false;
    for(std::size_t i=0;i<text.size();) {
        const unsigned char first=static_cast<unsigned char>(text[i++]);
        if(first<32 || first==127) return false;
        if(first<128) continue;
        if(first<194 || first>244) return false;
        const int width=first<224?2:first<240?3:4;
        unsigned value=first&(127>>width);
        for(int j=1;j<width;++j) {
            if(i==text.size() || (text[i]&192)!=128) return false;
            value=value*64+(text[i++]&63);
        }
        if((width==3 && value<2048) || (width==4 && value<65536) ||
           (value>=0xd800 && value<=0xdfff) || value>0x10ffff || value<160 ||
           (value>=0x2028 && value<=0x202e) || (value>=0x2066 && value<=0x2069)) return false;
    }
    return true;
}
} // namespace world
