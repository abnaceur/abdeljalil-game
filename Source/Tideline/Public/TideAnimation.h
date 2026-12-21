#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "TideAnimation.generated.h"

class UAnimSequence;

// The simulation owns the gait clock and the steering angle. Sample the
// original animation data at those times and blend in local bone space.
UCLASS(Transient)
class TIDELINE_API UTideAnimation : public UAnimInstance
{
    GENERATED_BODY()
public:
    void SetSamples(UAnimSequence* From,float FromTime,UAnimSequence* To,float ToTime,float Weight,UAnimSequence* Upper,float GuardWeight);
    uint32 Evaluations() const;
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;
};
