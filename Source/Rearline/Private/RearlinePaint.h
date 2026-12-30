#pragma once
#include "CoreMinimal.h"

namespace {
struct FChip { uint32 RGB;const TCHAR* Name; FColor Value()const{return FColor(RGB>>16,(RGB>>8)&255,RGB&255,255);} };
const FChip Chips[]={
{0xf6f7f2,TEXT("Фарфор")},{0xc7d0de,TEXT("Серебро")},{0x808990,TEXT("Титан")},{0x464f58,TEXT("Графит")},{0x171b23,TEXT("Уголь")},{0x050608,TEXT("Чёрный")},{0x937461,TEXT("Бронза")},{0xe9c581,TEXT("Шампань")},
{0x921e3a,TEXT("Вишня")},{0xe21a36,TEXT("Рубин")},{0xff4332,TEXT("Коралл")},{0xff700d,TEXT("Апельсин")},{0xffaa09,TEXT("Янтарь")},{0xffdc27,TEXT("Лимон")},{0xc5f436,TEXT("Лайм")},{0x45ce6e,TEXT("Зелёный")},
{0x075542,TEXT("Малахит")},{0x02af84,TEXT("Нефрит")},{0x1de4d9,TEXT("Бирюза")},{0x67ccff,TEXT("Лёд")},{0x0689f0,TEXT("Лазурь")},{0x1644ef,TEXT("Кобальт")},{0x17247a,TEXT("Индиго")},{0x131936,TEXT("Полночь")},
{0x512588,TEXT("Слива")},{0x8138ed,TEXT("Аметист")},{0xb59af4,TEXT("Лаванда")},{0xe331d8,TEXT("Орхидея")},{0xfc347f,TEXT("Фуксия")},{0xff9fa7,TEXT("Сакура")},{0xd8b898,TEXT("Песок")},{0x68764d,TEXT("Хаки")}};
inline FColor StudioColor(int Index){
    if(Index<32)return Chips[FMath::Max(0,Index)].Value();
    const float Hue=(Index/32-1)*90.f+(Index%8)*11.25f;
    const float Sat[]={.23f,.58f,.92f,.84f};
    const int Band=Index%32/8;
    return FLinearColor(Hue,Sat[Band],Band==3?.50f:1.f,1.f).HSVToLinearRGB().ToFColor(false);
}
struct FKitStyle {const TCHAR* Name;uint32 Body,Trim,Stripe,Accent;};
const FKitStyle Collections[3][13]={
{
    {TEXT("Без графики"),0,0,0,0},
    {TEXT("Blue Smoke"),0x1734cd,0x171927,0xffffff,0x00dcff},
    {TEXT("Bubblegum"),0xf04e93,0x291737,0xfde9ef,0x8a27ff},
    {TEXT("Tangerine"),0xff5914,0x262731,0xffdb38,0xffffff},
    {TEXT("Glacier"),0xe5ecef,0x28394f,0x078cff,0x102247},
    {TEXT("Lime Soda"),0x1b2025,0x252a2d,0xd2ff15,0xffffff},
    {TEXT("Lavender"),0x8655de,0x241832,0xffbddd,0x72fff4},
    {TEXT("Paddock"),0x101114,0x191b22,0xff6024,0xfefcf6},
    {TEXT("Café Crème"),0xe5d4af,0x3c2427,0x9a2639,0x180f12},
    {TEXT("Patina"),0x00a891,0x0c232a,0xf8e1ae,0xfc6d21},
    {TEXT("Black Cherry"),0x64182e,0x121318,0xe94754,0xf7d3af},
    {TEXT("Miami"),0x16bdda,0x162141,0xff247c,0xfde961},
    {TEXT("Violet Ice"),0x29234a,0x272733,0xb59bff,0x22cdfc}
},
{
    {TEXT("Без графики"),0,0,0,0},
    {TEXT("Factory 15"),0x0c1424,0x161826,0x134df0,0xbcfd27},
    {TEXT("Heritage 222"),0x1035be,0x151822,0xffffff,0x0fbaff},
    {TEXT("Sandstorm"),0xd7bda0,0x27252a,0x332b2a,0xe94d17},
    {TEXT("Polar 16"),0xefefec,0x171d33,0x1040cd,0x10bbe8},
    {TEXT("Voltage"),0x131626,0x141728,0x0864e9,0x11eeff},
    {TEXT("Phantom"),0x28103d,0x1e142d,0xa315ff,0xff54cb},
    {TEXT("Sunset 10"),0x1437bf,0x161328,0x00d5fc,0xfb217a},
    {TEXT("Speed Block"),0xfadd19,0x1c1b22,0x111217,0xffffff},
    {TEXT("Rally Red"),0xc71226,0x282734,0xffffff,0x151519},
    {TEXT("White Noise"),0xeaeae6,0x101115,0x373840,0xa6abaf},
    {TEXT("Neon Dust"),0x561bc9,0x181027,0xef4fd9,0xfeea3a},
    {TEXT("Midnight"),0x10121b,0x24242e,0x394153,0xd7bb7f}
},
{
    {TEXT("Без графики"),0,0,0,0},
    {TEXT("SP Cobalt"),0x202431,0x131626,0x214cff,0xd8c49b},
    {TEXT("Afterdark"),0x0f1221,0x14121d,0x00e0d4,0xff197f},
    {TEXT("Copper"),0x291d1c,0x161519,0xbc6d43,0xedd6af},
    {TEXT("Titanium"),0x89939d,0x1a1d21,0xf0f1f2,0x3964ff},
    {TEXT("Carbon"),0x14171a,0x141619,0xa2fa1b,0xe5eae4},
    {TEXT("Synthesis"),0x292339,0x1f1b35,0x9934ec,0x4addff},
    {TEXT("Oxide"),0x9a1725,0x171215,0xf74325,0xe3c9b8},
    {TEXT("Jade"),0x083a39,0x171b1d,0x31c9ae,0xe1be76},
    {TEXT("Liquid Gold"),0x16151c,0x23232a,0xf4bb55,0xffeac3},
    {TEXT("Storm"),0x394760,0x17181d,0x95afdc,0xff613e},
    {TEXT("Ultra"),0x262141,0x1c1924,0xfa3c74,0x8a83ff},
    {TEXT("Monochrome"),0xeeece9,0x101216,0x333844,0x9aa1ae}
}
};
inline FColor StudioRGB(uint32 V){return FColor(V>>16,(V>>8)&255,V&255);}
const TCHAR* const PrintsList[]={TEXT("#СЕЛА-ДАЛА"),TEXT("ХОРОШИЕ ДЕВОЧКИ"),TEXT("НЕ ПРИЖИМАЙСЯ!"),TEXT("REARLINE"),TEXT("STUNT CREW"),TEXT("2 STROKE"),TEXT("FULL SEND"),TEXT("APEX"),TEXT("RACE  01"),TEXT("450"),TEXT("Молния"),TEXT("Шахматы"),TEXT("Три полосы"),TEXT("Стрела"),TEXT("757 TEAM"),TEXT("FZM STUNT TEAM"),TEXT("WHEELIE BOYZ"),TEXT("REVIVAL TEAM"),TEXT("WOW BOYS TEAM"),TEXT("SLIDER"),TEXT("YZ450F"),TEXT("MT-09 SP"),TEXT("15"),TEXT("222"),TEXT("16"),TEXT("10"),TEXT("757"),TEXT("STUNT LIFE"),TEXT("RIDE LOCAL"),TEXT("NO LIMIT"),TEXT("PIT LANE"),TEXT("2T CLUB"),TEXT("12 OCLOCK"),TEXT("ONE WHEEL"),TEXT("SIDEWAYS"),TEXT("RACE DIVISION"),TEXT("DROP A GEAR"),TEXT("LOW SIDE"),TEXT("TWIN CAM"),TEXT("TURBO"),TEXT("Три когтя"),TEXT("Скорость"),TEXT("Импульс"),TEXT("Сетка"),TEXT("Крыло"),TEXT("Разряд")};
constexpr int PrintCount=UE_ARRAY_COUNT(PrintsList);
inline FColor MixPaint(float H,float S,float V){
    return FLinearColor(H,S,V,1).HSVToLinearRGB().ToFColor(false);
}
}
