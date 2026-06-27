#include "pch.h"

FNetViewer::FNetViewer(class UNetConnection* InConnection, class AActor* InInViewer, class AActor* InViewTarget)
    : Connection(InConnection), InViewer(InInViewer), ViewTarget(InViewTarget)
{
    if (Connection && Connection->PlayerController)
    {
        ViewLocation = ViewTarget ? ViewTarget->K2_GetActorLocation() : FVector(0.0f, 0.0f, 0.0f);
        
        FRotator ViewRotation = Connection->PlayerController->GetControlRotation();
        
        static void (*GetPlayerViewPoint)(class AActor*, FVector&, FRotator&) = 
            reinterpret_cast<decltype(GetPlayerViewPoint)>(IMAGEBASE + 0xFD1378);
        
        if (GetPlayerViewPoint)
        {
            GetPlayerViewPoint(Connection->PlayerController, ViewLocation, ViewRotation);
        }
        
        ViewDir = UKismetMathLibrary::Conv_RotatorToVector(ViewRotation);
    }
    else
    {
        ViewLocation = FVector(0.0f, 0.0f, 0.0f);
        ViewDir = FVector(1.0f, 0.0f, 0.0f);
    }
}
