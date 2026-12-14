#include "Interface/VigilWidget.h"
#include "Game/AshGame.h"
#include "Game/AshMage.h"
#include "Spells/StarHorizon.h"
#include "Undead/GraveWalker.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/CompositeFont.h"
#include "Styling/CoreStyle.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetLayoutLibrary.h"

namespace VigilUI
{
    const FLinearColor Ivory(.985f,.935f,.79f), Gold(.94f,.626f,.274f), Dust(.694f,.699f,.665f);
    const FLinearColor Fire(1,.32f,.077f), Frost(.23f,.76f,1), Ink(.0035f,.007f,.014f,.92f);
    const FLinearColor Star(.67f,.54f,1);
    FLinearColor Alpha(FLinearColor C,float A) { C.A *= FMath::Clamp(A,0.f,1.f); return C; }
    FVector2f Unit(float Angle) { return FVector2f(FMath::Cos(Angle),FMath::Sin(Angle)); }
    FString Clock(float Time)
    {
        int32 Sec = FMath::FloorToInt(Time);
        return FString::Printf(TEXT("%02d:%02d"), Sec/60, Sec%60);
    }

    struct FCanvas
    {
        const FGeometry& G;
        FSlateWindowElementList& Out;
        int32 L;
        float Scale,W,H;
        FCanvas(const FGeometry& Geo,FSlateWindowElementList& List,int32 Layer) : G(Geo),Out(List),L(Layer)
        {
            FVector2f Size = G.GetLocalSize();
            Scale = FMath::Max(.01f,FMath::Min(Size.X/1440.f,Size.Y/810.f));
            W = Size.X/Scale;
            H = Size.Y/Scale;
        }

        FPaintGeometry At(float X,float Y,float Width,float Height) const
        {
            return G.ToPaintGeometry(FVector2f(Width,Height), FSlateLayoutTransform(Scale,FVector2f(X,Y)*Scale));
        }

        void Rect(float X,float Y,float Width,float Height,FLinearColor Color)
        {
            if (Width <= 0 || Height <= 0) return;
            FSlateDrawElement::MakeBox(Out,L,At(X,Y,Width,Height),FCoreStyle::Get().GetBrush("WhiteBrush"),
                ESlateDrawEffect::None,Color);
        }
        void Shade(float X,float Y,float Width,float Height,FLinearColor A,FLinearColor B,bool bAcross)
        {
            TArray<FSlateGradientStop> Stops;
            Stops.Emplace(FVector2f(0,0),A);
            Stops.Emplace(FVector2f(Width,Height),B);
            FSlateDrawElement::MakeGradient(Out,L,At(X,Y,Width,Height),MoveTemp(Stops),bAcross ? Orient_Vertical:Orient_Horizontal);
        }
        void Line(FVector2f P,FVector2f Q,FLinearColor C,float Weight=1)
        {
            FSlateDrawElement::MakeLines(Out,L,At(0,0,W,H),TArray<FVector2f>{P,Q},ESlateDrawEffect::None,C,true,Weight);
        }
        void LineList(TArray<FVector2f> Points,FLinearColor C,float Weight=1)
        {
            FSlateDrawElement::MakeLines(Out,L,At(0,0,W,H),MoveTemp(Points),ESlateDrawEffect::None,C,true,Weight);
        }
        void Diamond(float X,float Y,float Radius,FLinearColor C,float Weight=1)
        {
            LineList({{X,Y-Radius},{X+Radius,Y},{X,Y+Radius},{X-Radius,Y},{X,Y-Radius}},C,Weight);
        }
        void Arc(FVector2f P,float R,FLinearColor Color,float Weight=1,float Start=-HALF_PI,float Total=2*PI)
        {
            TArray<FVector2f> Points;
            for (int I=0;I<=60;I++) Points.Add(P+Unit(Start+Total*I/60)*R);
            LineList(MoveTemp(Points),Color,Weight);
        }
        void Text(FString Label,float X,float Y,float Pt,FLinearColor C,float Align=.5f,bool bSerif=false,int32 Tracking=0)
        {
            static const auto Family = MakeShared<FCompositeFont>(FName("Regular"),
                FPaths::ProjectContentDir()/TEXT("MVZ/Fonts/LinLibertine_R_G.ttf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
            FSlateFontInfo Font = bSerif ? FSlateFontInfo(Family,Pt,TEXT("Regular")) :
                FCoreStyle::GetDefaultFontStyle(TEXT("Medium"),Pt);
            Font.LetterSpacing = Tracking;
            auto Service = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            const FVector2f D = Service->Measure(Label,Font);
            const float StartX = X-D.X*Align;
            const float StartY = Y-D.Y*.5f;
            FSlateDrawElement::MakeText(Out,L+1,At(StartX+1,StartY+2,D.X+3,D.Y+3),Label,Font,
                ESlateDrawEffect::None,Alpha(FLinearColor::Black,.76f*C.A));
            FSlateDrawElement::MakeText(Out,L+2,At(StartX,StartY,D.X+3,D.Y+3),Label,Font,ESlateDrawEffect::None,C);
        }
        void Rule(float X,float Y,float R)
        {
            Diamond(X,Y,5,Gold);
            Diamond(X,Y,2,Gold);
            for (float S : {-1.f,1.f})
            {
                Line({X+S*11,Y},{X+S*R,Y},Alpha(Gold,.65));
                Diamond(X+S*(R+6),Y,2,Gold);
            }
        }
        void Seal(FVector2f P,float Radius,float Time)
        {
            Arc(P,Radius*.5f,Gold,1.35);
            Arc(P,Radius*.61f,Alpha(Gold,.6));
            Arc(P,Radius*.89f,Alpha(Gold,.42));
            for (int i=0;i<16;i++)
            {
                const float A=i*PI/8;
                const FVector2f D=Unit(A), N(-D.Y,D.X);
                const float Length = (i%4==0 ? 1.31f : (i%2==0 ? 1.f:.8f));
                LineList({P+(D*.56f-N*.1f)*Radius,P+D*(Radius*Length),P+(D*.56f+N*.1f)*Radius},Gold,1);
                Line(P+D*(Radius*.65f),P+D*(Radius*Length*.9f),Alpha(Gold,.7f));
            }
            const FVector2f T=Unit(Time*.21f)*Radius*.89;
            Diamond(P.X+T.X,P.Y+T.Y,3, Ivory,2);
            Diamond(P.X-T.X,P.Y-T.Y,3, Ivory,2);
            Diamond(P.X,P.Y,Radius*.38f,Gold,1.4);
            Line(P-FVector2f(0,Radius*.29),P+FVector2f(0,Radius*.29),Ivory,1.6f);
            Arc(P,Radius*.12f,Ivory,1.5);
        }
        void Glyph(FVector2f P,float R,bool bIce,FLinearColor Color)
        {
            if (bIce)
            {
                for (int i=0;i<6;i++)
                {
                    const FVector2f V = Unit(PI*i/3-HALF_PI);
                    const FVector2f N(-V.Y,V.X);
                    Line(P,P+V*R,Color,2);
                    LineList({P+(V*.8f-N*.23f)*R,P+V*(.57f*R),P+(V*.8f+N*.23f)*R},Color,1.55f);
                }
                Arc(P,R*.34f,Color,1.35);
            }
            else
            {
                auto Mark = [&](float X,float Y){ return P+FVector2f(X*R,Y*R); };
                LineList({Mark(.05,-1.03),Mark(.52,-.43),Mark(.72,.19),Mark(.57,.71),Mark(.12,1),
                    Mark(-.43,.88),Mark(-.73,.42),Mark(-.71,-.28),Mark(-.41,.03),Mark(-.21,-.35),Mark(.05,-1.03)},Color,2);
                LineList({Mark(-.23,.84),Mark(-.32,.52),Mark(.06,-.2),Mark(.34,.48),Mark(.14,.94)},Color,1.7);
            }
        }
        void Eclipse(FVector2f P, float R, float Time)
        {
            Arc(P,R*.62f,Star,1.8);
            Arc(P,R*.76f,Alpha(Frost,.7),1,-Time,PI*.93f);
            TArray<FVector2f> Orbit;
            for (int I=0;I<=60;++I)
            {
                FVector2f V = Unit(PI*I/30)*R;
                Orbit.Add(P+FVector2f(V.X,.18f*V.Y-.23f*V.X));
            }
            LineList(MoveTemp(Orbit),Ivory,1.2f);
            const FVector2f Planet = P+Unit(-Time+.05f)*R*.76f;
            Diamond(Planet.X,Planet.Y,2.4,Frost,1.65f);
        }
        void Spell(float X,float Y,bool bFrost,float Cooldown,float Period,int Level)
        {
            const FVector2f P(X,Y);
            const FLinearColor Tint = bFrost ? Frost : Fire;
            static const FSlateRoundedBoxBrush Disc(FLinearColor::White,34.f);
            FSlateDrawElement::MakeBox(Out,L,At(X-34,Y-34,68,68),&Disc,ESlateDrawEffect::None,Alpha(Ink,.9f));
            ++L;
            Arc(P,34,Alpha(Tint,.36f),1);
            Arc(P,30,Alpha(Tint,.4f),1);
            Arc(P,34,Tint,2.4,-HALF_PI,2*PI*FMath::Clamp(1-Cooldown/Period,.002f,1.f));
            Diamond(X,Y-34,3,Ivory,1.5);
            if (Cooldown > 0) Text(FString::Printf(TEXT("%.1f"),Cooldown),X,Y,17,Ivory);
            else Glyph(P,18,bFrost,Tint);
            Text(bFrost ? TEXT("ПКМ"):TEXT("ЛКМ"),X,Y+53,11,Ivory,.5f,false,85);
            if (Level>0) Text(FString::Printf(TEXT("+%d"),Level),X+39,Y-24,10,Tint);
        }
        void Controls(float X,float Y)
        {
            Text(TEXT("WASD    Ходьба        Shift    Бег        Пробел    Прыжок        P    Пауза"),X,Y,12,Dust);
        }
    };
}

int32 UVigilWidget::NativePaint(const FPaintArgs& Args,const FGeometry& Geometry,const FSlateRect& Cull,
    FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool bEnabled) const
{
    using namespace VigilUI;
    AAshGame* Game = AshGame(this);
    if (!Game || !Game->Mage) return Layer;
    AAshMage* Mage = Game->Mage;
    VigilUI::FCanvas U(Geometry,Out,Layer+1);
    const float W=U.W, H=U.H, X=W*.5f, Y=H*.5f;
    const float T=Game->PhaseTime;
    const auto Clear = FLinearColor::Transparent;
    if (Game->Phase == ERound::Title)
    {
        const float A = FMath::Min(W*.263f,443.f);
        U.Shade(0,0,W*.71f,H,Ink,Clear,true);
        U.Shade(0,0,W*.56f,H,Alpha(Ink,.75f),Clear,true);
        U.Shade(0,H-142,W,142,Clear,Ink,false);
        U.L+=3;
        U.Seal({A,Y-231},44,T);
        U.Text(TEXT("MAGIC"),A,Y-107,78,Ivory,.5,true,138);
        U.Text(TEXT("VZ"),A,Y-24,21,Gold,.5,true,190);
        for (float S : {-1.f,1.f})
        {
            U.Line({A+S*44,Y-24},{A+S*195,Y-24},Alpha(Gold,.68f));
            U.Diamond(A+S*201,Y-24,3,Gold);
        }
        U.Text(TEXT("ZOMBIES"),A,Y+54,70,Ivory,.5,true,93);
        const float Beat=.74f+.22f*FMath::Sin(2.2f*T);
        U.Diamond(A-146,Y+184,6,Alpha(Gold,Beat),1.5f);
        U.Diamond(A+146,Y+184,6,Alpha(Gold,Beat),1.5f);
        U.Text(TEXT("Начать игру"),A,Y+180,26,Ivory,.5,true,38);
        U.Text(TEXT("ENTER   /   ЛКМ"),A,Y+221,11,Alpha(Gold,Beat),.5,false,143);
        if (Game->BestScore) U.Text(FString::Printf(TEXT("Рекорд   %d"),Game->BestScore),A,Y+285,14,Dust);
        U.Text(TEXT("ЛКМ    Огненный шар"),62,H-43,12,Fire,0);
        U.Text(TEXT("ПКМ    Ледяной конус"),286,H-43,12,Frost,0);
        U.Text(TEXT("E    Звёздный предел"),526,H-43,12,Star,0);
        U.Controls(W-367,H-43);
        return U.L+3;
    }
    const bool bPaused = UGameplayStatics::IsGamePaused(this);
    const AStarHorizon* Scope = Game->Horizon;
    if (!bPaused && Scope && Scope->InShot())
    {
        const float Time = Scope->Age;
        const auto Step = [Time](float A,float B) { return FMath::SmoothStep(A,B,Time); };
        using Cue = AStarHorizon;
        const float Mask = H*.105f*(1-Step(Cue::UnveilTime-.17f,Cue::ReturnTime));
        U.Rect(0,0,W,Mask,FLinearColor::Black);
        U.Rect(0,H-Mask,W,Mask,FLinearColor::Black);
        U.Rect(0,0,W,H,Alpha(FLinearColor::Black,1-Step(.07,.49)));
        const float Burst = Step(3.1f,Cue::StrikeTime)*(1-Step(Cue::StrikeTime,3.65f));
        U.Rect(0,Mask,W,H-2*Mask,Alpha(FLinearColor(.71,.87,1),Burst*.92f));
        float Mark = Step(.65,1.32)*(1-Step(2.56,3.04));
        if (Mark>0) U.Text(TEXT("РАСШИРЕНИЕ ТЕРРИТОРИИ"),X,H-Mask*.51,13,Alpha(Star,Mark),.5,false,325);
        Mark = Step(6.03,6.34)*(1-Step(7.42,Cue::WitnessTime));
        if (Mark>0) U.Text(TEXT("Звёздный предел"),X,H-Mask*.53,29,Alpha(Ivory,Mark),.5,true,156);
        auto Cut = [&](float At,float In,float OutTime)
        {
            return Step(At-In,At)*(1-Step(At,At+OutTime));
        };
        const float Fade = Cut(Cue::UnveilTime,.19,.16)+.50f*Cut(Cue::RepriseTime,.13,.17)
            + .79f*Cut(Cue::WitnessTime,.13,.16);
        U.Rect(0,0,W,H,Alpha(FLinearColor(.018,.012,.06),Fade*.82f));
        U.Rect(0,Mask,W,H-2*Mask,Alpha(FLinearColor(.72,.49,1),.29f*Cut(Cue::ImpactTime,.035,.16)));
        return U.L+3;
    }
    if (bPaused || Game->Phase == ERound::Intermission || Game->Phase == ERound::Defeat)
    {
        const bool bEnd = Game->Phase == ERound::Defeat;
        const float Vis = bEnd ? FMath::Clamp((T-1.77f)*1.28f,0.f,1.f) : 1;
        U.Rect(0,0,W,H,Alpha(Ink,.83f*Vis));
        if (Vis < .88) return U.L;
        U.L+=3;
        if (bPaused)
        {
            U.Seal({X,Y-160},42,0);
            U.Text(TEXT("Пауза"),X,Y-63,49,Ivory,.5f,true);
            U.Rule(X,Y,165);
            U.Text(TEXT("ЛКМ    Огненный шар          ПКМ    Ледяной конус"),X,Y+63,15,Ivory);
            U.Controls(X,Y+104);
            U.Text(TEXT("E    Звёздный предел    ·    Обращает замерших зомби в пепел"),X,Y+147,13,Star);
            U.Text(GetWorld()->WorldType == EWorldType::Game
                ? TEXT("P    Продолжить          Q    Выйти из игры")
                : TEXT("P    Продолжить"),X,Y+207,18,Gold);
        }
        else if (bEnd)
        {
            U.Text(Game->bNewRecord?TEXT("НОВЫЙ РЕКОРД"):TEXT("ИГРА ОКОНЧЕНА"),X,Y-182,15,Gold,.5,false,210);
            U.Text(FString::Printf(TEXT("%d очк."),Game->Score),X,Y-86,61,Ivory,.5,true);
            U.Rule(X,Y-19,238);
            U.Text(FString::Printf(TEXT("Волна  %d        Время  %s        Убито  %d"),Game->Wave,*Clock(Game->Survival),Game->Kills),X,Y+44,17,Ivory);
            U.Text(FString::Printf(TEXT("Лучший счёт   %d"),Game->BestScore),X,Y+92,14,Dust);
            U.Text(TEXT("R    Новая игра"),X,Y+201,18,Gold);
        }
        else
        {
            U.Text(FString::Printf(TEXT("ВОЛНА %d ПРОЙДЕНА"),Game->Wave),X,Y-288,14,Gold,.5,false,164);
            U.Text(TEXT("Выбери дар"),X,Y-223,43,Ivory,.5,true);
            U.Text(TEXT("Любой дар восстанавливает 15 здоровья"),X,Y-157,13,Dust);
            const int Levels[] = {Mage->HeartLevel, Mage->FlameLevel, Mage->IceLevel, Mage->StarLevel};
            const FLinearColor Tints[] = {Gold, Fire, Frost, Star};
            const TCHAR* Names[] = {TEXT("Сердце"),TEXT("Пламя"),TEXT("Иней"),TEXT("Звезда")};
            const FString Stats[] = {TEXT("+15 к запасу, ещё +45 здоровья"),TEXT("+12% к радиусу взрыва"),
                TEXT("+0,18 с ко времени заморозки"),
                Mage->StarLevel>=3 ? FString(TEXT("Заряд за 5 убийств")) :
                    FString::Printf(TEXT("Убийств для заряда   %d  →  %d"),Mage->StarCost(),Mage->StarCost()-1)};
            const TCHAR* Bonus[] = {TEXT("+3 здоровья за убийство"),TEXT("Бросок каждые 0,64 с"),
                TEXT("+25% к дальности конуса"),TEXT("Мгновенный полный заряд")};
            for (int i=0;i<4;i++)
            {
                const float CX = X+(i-1.5f)*335;
                const int Level = Levels[i];
                const bool Maxed = i==3 && Level>=3;
                const FLinearColor Accent = Maxed ? Dust : Tints[i];
                U.Shade(CX-155,Y-100,310,318,Alpha(Accent,.075f),Clear,false);
                U.Line({CX-155,Y-100},{CX+155,Y-100},Alpha(Accent,.46f));
                U.L++;
                if (i==0) U.Seal({CX,Y-37},30,T);
                else if (i==3) U.Eclipse({CX,Y-37},38,T);
                else U.Glyph({CX,Y-37},29,i==2,Accent);
                U.Text(Names[i],CX,Y+23,24,Ivory,.5,true);
                U.Text(Maxed ? FString(TEXT("МАКСИМУМ")) : FString::Printf(TEXT("УРОВЕНЬ   %d   →   %d"),Level,Level+1),CX,Y+62,10,Accent,.5,false,110);
                U.Text(Stats[i],CX,Y+97,12,Ivory);
                if (i==2 && Mage->IcePeriod>2.4f) U.Text(TEXT("Перезарядка быстрее на 0,45 с"),CX,Y+120,11,Dust);
                const bool Earned = Level>=3;
                U.Text(Earned?TEXT("ОТКРЫТО"):TEXT("БОНУС УРОВНЯ 3"),CX,Y+161,9,Level>=2 ? Accent : Dust,.5,false,98);
                U.Text(Bonus[i],CX,Y+187,12,Level>=2 ? Accent : Dust);
                if (!Maxed)
                {
                    U.Diamond(CX,Y+250,26,Accent,1.3);
                    U.Text(FString::FromInt(i+1),CX,Y+249,16,Accent);
                }
                U.L+=3;
            }
            U.Text(TEXT("Выбери дар клавишами 1–4, чтобы начать следующую волну"),X,Y+313,12,Dust);
        }
        return U.L+3;
    }

    U.Shade(0,0,W,145,Alpha(Ink,.79f),Clear,false);
    U.Shade(0,H-155,W,155,Clear,Alpha(Ink,.78f),false);
    if (Mage->DamageFlash>0)
    {
        const FLinearColor Wound(.76,.009,.006,Mage->DamageFlash*.8);
        U.Shade(0,0,W*.24f,H,Wound,Clear,true);
        U.Shade(W*.76f,0,W*.24f,H,Clear,Wound,true);
    }
    U.L+=3;
    U.Seal({69,62},25,T);
    U.Text(TEXT("ЗДОРОВЬЕ"),109,48,11,Ivory,0,false,114);
    U.Text(FString::Printf(TEXT("%.0f / %.0f"),Mage->Health,Mage->MaxHealth),376,48,12,Ivory,1);
    U.Rect(109,68,267,11,Ink);
    U.Rect(110,69,265*FMath::Clamp(Mage->Health/Mage->MaxHealth,0.f,1.f),9,FLinearColor(.61,.041,.035));
    U.Rect(110,69,265*FMath::Clamp(Mage->Health/Mage->MaxHealth,0.f,1.f),2,FLinearColor(.98,.235,.093));
    U.Line({108,82},{377,82},Alpha(Gold,.72));
    U.Diamond(381,74,5,Gold);
    if (Scope)
    {
        const bool Active = Scope->IsOpen();
        const int Need = Mage->StarCost();
        const bool Charged = Mage->StarCharge >= Need;
        const FLinearColor Color = Active ? Frost : Star;
        if (Active || Scope->Afterglow>0)
        {
            const float Burst = Active
                ? FMath::SmoothStep(AStarHorizon::EndTime-.26f,AStarHorizon::EndTime,Scope->Age)
                : Scope->Afterglow/.38f;
            U.Rect(0,0,W,H,Alpha(FLinearColor(.6,.65,1),.46f*Burst));
        }
        U.Shade(0,88,404,76,Alpha(Ink,.64f),Clear,true);
        U.Eclipse({69,122},23,T);
        FString Label = TEXT("Звёздный предел");
        if (Mage->StarDenied>0)
            Label = Charged ? TEXT("Нужна опора и свободные руки") : TEXT("Убивай зомби для заряда");
        U.Text(FString(TEXT("E    "))+Label,109,111,11,Color,0);
        const FString Count = Active ? FString::Printf(TEXT("%.1f с"),AStarHorizon::EndTime-Scope->Age) :
            (Charged ? FString(TEXT("ГОТОВО")) : FString::Printf(TEXT("%d / %d"),Mage->StarCharge,Need));
        if (Mage->StarDenied<=0) U.Text(Count,376,111,10,Ivory,1,false,58);
        if (Active)
            U.Rect(109,131,267*(AStarHorizon::EndTime-Scope->Age)/(AStarHorizon::EndTime-AStarHorizon::ReturnTime),4,Color);
        else for (int i=0;i<Need;i++)
        {
            float Seg = 270.f/Need;
            U.Rect(109+i*Seg,131,Seg-3,4,i<Mage->StarCharge ? Color : Alpha(Dust,.3f));
        }
    }
    U.Text(Clock(Game->Survival),X,46,24,Ivory,.5,true,25);
    U.Text(FString::Printf(TEXT("ВОЛНА  %02d"),Game->Wave),X,79,11,Gold,.5,false,130);
    U.Text(TEXT("СЧЁТ"),W-51,43,11,Gold,1,false,110);
    U.Text(FString::Printf(TEXT("%06d"),Game->Score),W-51,75,22,Ivory,1,true,39);
    U.Text(TEXT("УБИТО"),W-211,43,11,Gold,1,false,110);
    U.Text(FString::FromInt(Game->Kills),W-211,75,22,Ivory,1,true);
    if (Game->Combo > 1)
        U.Text(FString::Printf(TEXT("Серия  ×%d"),Game->Combo),W-51,115,14,Fire,1);

    // High-contrast reticle and impact confirmation. Edge wedges locate offscreen threats.
    for (int i=0;i<4;i++)
    {
        FVector2f D=Unit(i*HALF_PI);
        U.Line(FVector2f(X,Y)+D*6,FVector2f(X,Y)+D*13,Alpha(Ink,.9f),3.7f);
        U.Line(FVector2f(X,Y)+D*6,FVector2f(X,Y)+D*13,Ivory,1.65f);
        if (Mage->HitFlash>0)
        {
            D=Unit(i*HALF_PI+PI*.25);
            U.Line(FVector2f(X,Y)+D*11,FVector2f(X,Y)+D*20,Gold,2.25f);
        }
    }
    U.Diamond(X,Y,1.6f,Ivory,2);
    if (Mage->CastLength>0 && !Mage->bReleased)
        U.Arc({X,Y},22,Mage->bFrostCast?Frost:Fire,2,-HALF_PI,2*PI*FMath::Min(1.f,Mage->CastElapsed/Mage->ReleaseTime));
    if (Game->AwardTime > 0)
        U.Text(FString::Printf(TEXT("+%d"),Game->LastAward),X+39,Y-54+Game->AwardTime*35,14,Alpha(Gold,Game->AwardTime*1.6f),0);
    for (const AGraveWalker* Z : Game->Enemies)
    {
        if (!IsValid(Z)) continue;
        FVector Delta=Mage->GetActorRotation().UnrotateVector(Z->GetActorLocation()-Mage->GetActorLocation());
        float Distance=Delta.Size2D();
        if (Distance > 970 && Z->bEngaged && Game->Enemies.Num()>2) continue;
        const float A = FMath::Atan2(Delta.Y,Delta.X)-HALF_PI;
        const FVector2f D=Unit(A), N(-D.Y,D.X);
        const FLinearColor Tint = Z->bChilled?Frost:(Z->bEnraged||Z->RoarTime>0?Fire:Gold);
        if (Delta.X < Distance*.76f)
        {
            const FVector2f Point = FVector2f(X,Y) + D*FMath::Min(X*.81f/FMath::Max(.01f,FMath::Abs(D.X)),Y*.68f/FMath::Max(.01f,FMath::Abs(D.Y)));
            U.LineList({Point-D*11+N*7,Point,Point-D*11-N*7},Tint,2.3f);
        }
        else if (Z->HitFeedback > 0 || Z->RoarTime > 0)
        {
            FVector2D Pixel;
            if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(),Z->GetActorLocation()+FVector(0,0,133),Pixel,true))
            {
                U.Rect(Pixel.X/ U.Scale-27,Pixel.Y/U.Scale,54,5,Ink);
                U.Rect(Pixel.X/ U.Scale-26,Pixel.Y/U.Scale+1,52*(Z->Health/100),3,Tint);
            }
        }
    }
    U.Spell(X-54,H-103,false,Mage->FireCD,Mage->FirePeriod,Mage->FlameLevel);
    U.Spell(X+54,H-103,true,Mage->IceCD,Mage->IcePeriod,Mage->IceLevel);
    if (Game->Wave==1 && Game->Survival<13)
    {
        U.Text(TEXT("Огненный шар"),X-112,H-103,13,Ivory,1);
        U.Text(TEXT("Ледяной конус"),X+112,H-103,13,Ivory,0);
    }
    if (Game->BannerTime>0)
    {
        U.Text(FString::Printf(TEXT("Волна %d"),Game->Wave),X,H*.236f,29,Alpha(Ivory,Game->BannerTime),.5,true,62);
    }
    return U.L+3;
}
