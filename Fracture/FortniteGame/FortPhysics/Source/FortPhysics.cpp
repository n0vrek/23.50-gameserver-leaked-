#include "pch.h"
#include "../Header/FortPhysics.h"

#include "../../FortInventory/Header/FortInventory.h"

float FRotator::ClampAxis(float Angle)
{
    UKismetMathLibrary::FMod(Angle, 360.f, reinterpret_cast<double*>(&Angle)); 
    
    if (Angle < 0.f)
        Angle += 360.f;
    return Angle;
}


FRotator FQuat::Rotator()
{
    const float SingularityTest = Z * X - W * Y;
    const float YawY = 2.f * (W * Z + X * Y);
    const float YawX = (1.f - 2.f * (UKismetMathLibrary::Square(Y) + UKismetMathLibrary::Square(Z)));

    const float SINGULARITY_THRESHOLD = 0.4999995f;
    const float RAD_TO_DEG = 57.29577951308232f;
    FRotator RotatorFromQuat{};

    if (SingularityTest < -SINGULARITY_THRESHOLD)
    {
        RotatorFromQuat.Pitch = -90.f;
        RotatorFromQuat.Yaw = UKismetMathLibrary::Atan2(YawY, YawX) * RAD_TO_DEG;
        RotatorFromQuat.Roll = FRotator::NormalizeAxis(-RotatorFromQuat.Yaw - (2.f * UKismetMathLibrary::Atan2(X, W) * RAD_TO_DEG));
    }
    else if (SingularityTest > SINGULARITY_THRESHOLD)
    {
        RotatorFromQuat.Pitch = 90.f;
        RotatorFromQuat.Yaw = UKismetMathLibrary::Atan2(YawY, YawX) * RAD_TO_DEG;
        RotatorFromQuat.Roll = FRotator::NormalizeAxis(RotatorFromQuat.Yaw - (2.f * UKismetMathLibrary::Atan2(X, W) * RAD_TO_DEG));
    }
    else
    {
        RotatorFromQuat.Pitch = UKismetMathLibrary::asin(2.f * (SingularityTest)) * RAD_TO_DEG;
        RotatorFromQuat.Yaw = UKismetMathLibrary::Atan2(YawY, YawX) * RAD_TO_DEG;
        RotatorFromQuat.Roll = UKismetMathLibrary::Atan2(-2.f * (W * X + Y * Z), (1.f - 2.f * (UKismetMathLibrary::Square(X) + UKismetMathLibrary::Square(Y)))) * RAD_TO_DEG;
    }

    return RotatorFromQuat;
}

double UnwindDegrees(double Angle) {
    Angle = fmod(Angle, 360.0);
    
    if (Angle < 0.0)
        Angle += 360.0;
    
    if (Angle > 180.0)
        Angle -= 360.0;
    
    return Angle;
}

void FortPhysics::ServerMove(AFortPhysicsPawn* Pawn, FFrame& Stack)
{
    FReplicatedPhysicsPawnState State;
    Stack.StepCompiledIn(&State);
    Stack.IncrementCode();

    UPrimitiveComponent* RootComponent = Pawn->RootComponent->Cast<UPrimitiveComponent>();

    if (RootComponent)
    {
        FRotator RealRotation = State.Rotation.Rotator();

        RealRotation.Yaw = UnwindDegrees(RealRotation.Yaw);

        RealRotation.Pitch = 0;
        RealRotation.Roll = 0;

        RootComponent->K2_SetWorldLocationAndRotation(State.Translation, RealRotation, false, nullptr, true);
        RootComponent->K2_SetRelativeRotation(RealRotation, false, nullptr, true);
        RootComponent->K2_SetRelativeLocation(State.Translation, false, nullptr, true);
        RootComponent->SetPhysicsLinearVelocity(State.LinearVelocity, 0, FName(0));
        RootComponent->SetPhysicsAngularVelocityInDegrees(State.AngularVelocity, 0, FName(0));
    }
}

void FortPhysics::Init()
{
    Runtime::Exec("/Script/FortniteGame.FortPhysicsPawn.ServerMove", ServerMove);
    Runtime::Exec("/Script/FortniteGame.FortPhysicsPawn.ServerMoveReliable", ServerMove);
}
