#include "Game/Mac/WindowPointer.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericWindow.h"
#include "Widgets/SWindow.h"
#include "Mac/CocoaThread.h"

namespace
{
    class FWindowPointer final : public FMVZWindowPointer
    {
        id Monitor = nil;
        NSPoint Last = NSZeroPoint;
        NSTimeInterval LastTime = -1.;
        FCriticalSection Guard;
        FVector2D Pending = FVector2D::ZeroVector;
        double Stamp = 0;

        void Sample(NSEvent* Event)
        {
            const NSPoint Point = Event.locationInWindow;
            const double Gap = Event.timestamp - LastTime;
            const FVector2D Motion(Point.x - Last.x, Point.y - Last.y);
            Last = Point;
            LastTime = Event.timestamp;
            // Normal devices are already handled by Slate. A raw zero is dropped
            // before it reaches the viewport, even if the absolute point moved.
            if (Event.deltaX != 0 || Event.deltaY != 0 || Gap < 0 || Gap > .20 ||
                Motion.IsNearlyZero() || Motion.SizeSquared() > 320.*320.) return;
            FScopeLock Lock(&Guard);
            const double Now = FPlatformTime::Seconds();
            if (Now - Stamp > .10) Pending = FVector2D::ZeroVector;
            Pending += Motion;
            Stamp = Now;
        }

    public:
        explicit FWindowPointer(void* Handle)
        {
            MainThreadCall(^{
                // This monitor sees only pointer motion sent to this application.
                // Match the exact game window so other editor panels are untouched.
                const NSEventMask Mask = NSEventMaskMouseMoved | NSEventMaskLeftMouseDragged |
                    NSEventMaskRightMouseDragged | NSEventMaskOtherMouseDragged;
                Monitor = [NSEvent addLocalMonitorForEventsMatchingMask:Mask handler:^NSEvent*(NSEvent* Event) {
                    if ((__bridge void*)Event.window == Handle && Event.window.isKeyWindow)
                        this->Sample(Event);
                    return Event;
                }];
            });
        }

        virtual ~FWindowPointer() override
        {
            MainThreadCall(^{
                if (Monitor) [NSEvent removeMonitor:Monitor];
                Monitor = nil;
            });
        }

        virtual FVector2D Consume() override
        {
            FScopeLock Lock(&Guard);
            const FVector2D Out = FPlatformTime::Seconds()-Stamp < .10 ? Pending : FVector2D::ZeroVector;
            Pending = FVector2D::ZeroVector;
            return Out;
        }
    };
}

TSharedPtr<FMVZWindowPointer> FMVZWindowPointer::Attach(UGameViewportClient* Client)
{
    const TSharedPtr<SWindow> Window = Client->GetWindow();
    if (!Window || !Window->GetNativeWindow()) return nullptr;
    void* Handle = Window->GetNativeWindow()->GetOSWindowHandle();
    if (!Handle) return nullptr;
    return MakeShared<FWindowPointer>(Handle);
}
