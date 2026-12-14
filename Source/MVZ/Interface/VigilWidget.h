#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VigilWidget.generated.h"

UCLASS()
class MVZ_API UVigilWidget : public UUserWidget
{
    GENERATED_BODY()
protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
        const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style,
        bool bEnabled) const override;
};
