#pragma once
#include "CoreMinimal.h"

namespace {
struct FChip { uint32 RGB;const TCHAR* Name; FColor Value()const{return FColor(RGB>>16,(RGB>>8)&255,RGB&255,255);} };
const FChip Chips[]={
{0xf6f7f2,TEXT("Фарфор")},{0xc7d0de,TEXT("Серебро")},{0x808990,TEXT("Титан")},{0x464f58,TEXT("Графит")},{0x171b23,TEXT("Уголь")},{0x050608,TEXT("Чёрный")},{0x937461,TEXT("Бронза")},{0xe9c581,TEXT("Шампань")},
{0x921e3a,TEXT("Вишня")},{0xe21a36,TEXT("Рубин")},{0xff4332,TEXT("Коралл")},{0xff700d,TEXT("Апельсин")},{0xffaa09,TEXT("Янтарь")},{0xffdc27,TEXT("Лимон")},{0xc5f436,TEXT("Лайм")},{0x45ce6e,TEXT("Зелёный")},
{0x075542,TEXT("Малахит")},{0x02af84,TEXT("Нефрит")},{0x1de4d9,TEXT("Бирюза")},{0x67ccff,TEXT("Лёд")},{0x0689f0,TEXT("Лазурь")},{0x1644ef,TEXT("Кобальт")},{0x17247a,TEXT("Индиго")},{0x131936,TEXT("Полночь")},
{0x512588,TEXT("Слива")},{0x8138ed,TEXT("Аметист")},{0xb59af4,TEXT("Лаванда")},{0xe331d8,TEXT("Орхидея")},{0xfc347f,TEXT("Фуксия")},{0xff9fa7,TEXT("Сакура")},{0xd8b898,TEXT("Песок")},{0x68764d,TEXT("Хаки")}};
inline FColor MixPaint(float H,float S,float V){
    return FLinearColor(H,S,V,1).HSVToLinearRGB().ToFColor(false);
}
}
