#pragma once

#include "CoreMinimal.h"

class UGameViewportClient;

// Local absolute pointing devices can move the pointer without sending a raw delta.
class FMVZWindowPointer
{
public:
    static TSharedPtr<FMVZWindowPointer> Attach(UGameViewportClient* Client);
    virtual ~FMVZWindowPointer() = default;
    virtual FVector2D Consume() = 0;
};
