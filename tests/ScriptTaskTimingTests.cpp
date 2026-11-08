#include <doctest/doctest.h>
#include <algorithm>
#include <iostream>
#include "ScriptTaskTimingModel.h"

namespace {
using Row=std::array<int64_t,4>;
// Literal observations for phase 0..49, independently reviewable golden table.
constexpr std::array<Row,50> expected{{
    {250,1150,2000,2900},{249,1149,1999,2899},{248,1148,1998,2898},{247,1147,1997,2897},
    {246,1146,1996,2896},{245,1145,1995,2895},{244,1144,1994,2894},{243,1143,1993,2893},
    {242,1142,1992,2892},{241,1141,1991,2891},{240,1140,1990,2890},{239,1139,1989,2889},
    {238,1138,1988,2888},{237,1137,1987,2887},{236,1136,1986,2886},{235,1135,1985,2885},
    {234,1134,1984,2884},{233,1133,1983,2883},{232,1132,1982,2882},{231,1131,1981,2881},
    {230,1130,1980,2880},{229,1129,1979,2879},{228,1128,1978,2878},{227,1127,1977,2877},
    {226,1126,1976,2876},{225,1125,1975,2875},{224,1124,1974,2874},{223,1123,1973,2873},
    {222,1122,1972,2872},{221,1121,1971,2871},{270,1170,2020,2920},{269,1169,2019,2919},
    {268,1168,2018,2918},{267,1167,2017,2917},{266,1166,2016,2916},{265,1165,2015,2915},
    {264,1164,2014,2914},{263,1163,2013,2913},{262,1162,2012,2912},{261,1161,2011,2911},
    {260,1160,2010,2910},{259,1159,2009,2909},{258,1158,2008,2908},{257,1157,2007,2907},
    {256,1156,2006,2906},{255,1155,2005,2905},{254,1154,2004,2904},{253,1153,2003,2903},
    {252,1152,2002,2902},{251,1151,2001,2901}
}};
constexpr std::array<int64_t,50> heavyFirst{{250,249,248,247,246,245,244,243,242,241,240,
    289,288,287,286,285,284,283,282,281,280,279,278,277,276,275,274,273,272,271,
    270,269,268,267,266,265,264,263,262,261,260,259,258,257,256,255,254,253,252,251}};
constexpr std::array<int64_t,50> heavySecond{{650,649,648,647,646,645,644,643,642,641,
    640,639,638,637,636,635,634,633,632,631,630,629,628,627,626,625,624,623,622,621,
    620,619,618,617,616,615,614,613,612,611,610,609,608,657,656,655,654,653,652,651}};
constexpr std::array<int64_t,50> katana{{150,199,198,197,196,195,194,193,192,191,190,
    189,188,187,186,185,184,183,182,181,180,179,178,177,176,175,174,173,172,171,
    170,169,168,167,166,165,164,163,162,161,160,159,158,157,156,155,154,153,152,151}};
std::array<double,3> stats(std::vector<int64_t> values) {
    std::sort(values.begin(),values.end());
    return {double(values.front()), (values[(values.size()-1)/2]+values[values.size()/2])/2., double(values.back())};
}
}

TEST_CASE("Task timing Bedrock phase sweep pins every nested and parallel stage") {
    for(int phase=0;phase<50;++phase) {
        CAPTURE(phase);
        auto chain=taskmodel::run(false,phase,0,{600,8000,7000,8000},true);
        for(int i=0;i<4;++i) CHECK(chain[i]==expected[phase][i]);
        CHECK(taskmodel::run(false,phase,0,{600},false)[0]==expected[phase][0]);
        auto heavy=taskmodel::run(false,phase,0,{700,4000},false);
        CHECK(heavy[0]==heavyFirst[phase]); CHECK(heavy[1]==heavySecond[phase]);
        CHECK(taskmodel::run(false,phase,0,{300},false)[0]==katana[phase]);
    }
}

TEST_CASE("Task timing Java reference phase sweep reports all stages and paired skew") {
    struct Scenario {char const* name; std::vector<int> delays; bool nested;};
    for(auto scenario:std::vector<Scenario>{{"trident2",{600,8000,7000,8000},true},
        {"light",{600},false},{"heavy1",{700,4000},false},{"katana",{300},false}}) {
        std::vector<std::vector<int64_t>> b(scenario.delays.size()),j(b.size()),diff(b.size());
        for(int phase=0;phase<50;++phase) {
            auto once=taskmodel::run(false,phase,0,scenario.delays,scenario.nested);
            for(size_t i=0;i<b.size();++i)b[i].push_back(once[i]);
            for(int end=0;end<50;++end) {
                auto twice=taskmodel::run(true,phase,end,scenario.delays,scenario.nested);
                for(size_t i=0;i<b.size();++i) { REQUIRE(twice[i]>=0); j[i].push_back(twice[i]); diff[i].push_back(once[i]-twice[i]); }
            }
        }
        for(size_t i=0;i<b.size();++i) {
            std::cout<<"taskmodel scenario="<<scenario.name<<" stage="<<i+1;
            for(auto const& [name,v]:std::array<std::pair<char const*,std::vector<int64_t>>,3>{{{"B",b[i]},{"J",j[i]},{"B-J",diff[i]}}}) {
                auto s=stats(v); std::cout<<" "<<name<<"="<<s[0]<<"/"<<s[1]<<"/"<<s[2];
            }
            std::cout<<"\n";
        }
        if(scenario.nested) {
            CHECK(stats(j[3])==std::array<double,3>{1981,2055,2099});
            CHECK(stats(diff[3])==std::array<double,3>{800,850,934});
        }
    }
}

TEST_CASE("Task timing Java source checkpoints reconcile 0.4.54 single delay table") {
    for(auto row:std::array<std::array<int,3>,7>{{{300,150,110},{600,250,160},{700,250,200},
        {4000,650,450},{6000,750,550},{7000,850,600},{8000,900,650}}}) {
        CHECK(taskmodel::run(false,0,10,{row[0]},false)[0]==row[1]);
        CHECK(taskmodel::run(true,0,10,{row[0]},false)[0]==row[2]);
    }
}
