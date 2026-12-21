#include "TideAnimation.h"

#include "Animation/AnimationPoseData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "ReferenceSkeleton.h"

namespace {
// The pawn retains all sequences for its lifetime. The proxy consumes a
// snapshot, so an animation worker never reads the game or controller.
struct FTideAnimProxy final : FAnimInstanceProxy {
    const UAnimSequence* First=nullptr;
    const UAnimSequence* Second=nullptr;
    double FirstTime=0,SecondTime=0;
    float Alpha=1,Cover=0;
    const UAnimSequence* Arms=nullptr;
    uint32 Evaluated=0;

    explicit FTideAnimProxy(UAnimInstance* Owner) : FAnimInstanceProxy(Owner) {}
    virtual bool Evaluate(FPoseContext& Output) override
    {
        if(!Second){
            Output.ResetToRefPose();
            return true;
        }
        FAnimationPoseData Pose(Output);
        if(Alpha>=.9999f||!First){
            Second->GetAnimationPose(Pose,FAnimExtractContext(SecondTime));
        }else{
            FPoseContext A(Output),B(Output);
            FAnimationPoseData Previous(A),Next(B);
            First->GetAnimationPose(Previous,FAnimExtractContext(FirstTime));
            Second->GetAnimationPose(Next,FAnimExtractContext(SecondTime));
            FAnimationRuntime::BlendTwoPosesTogether(Next,Previous,Alpha,Pose);
        }
        if(Cover>0&&Arms){
            FPoseContext Upper(Output);
            FAnimationPoseData UpperPose(Upper);
            Arms->GetAnimationPose(UpperPose,FAnimExtractContext(.19));
            const auto& Bones=Output.Pose.GetBoneContainer();
            const auto& Ref=Bones.GetReferenceSkeleton();
            const int32 Spine=Ref.FindBoneIndex(TEXT("spine_01"));
            if(Spine!=INDEX_NONE){
                for(auto I:Output.Pose.ForEachBoneIndex()){
                    const int32 MeshIndex=Bones.MakeMeshPoseIndex(I).GetInt();
                    if(MeshIndex==Spine||Ref.BoneIsChildOf(MeshIndex,Spine))
                        Output.Pose[I].BlendWith(Upper.Pose[I],Cover);
                }
            }
        }
        ++Evaluated;
        return true;
    }
};
}

FAnimInstanceProxy* UTideAnimation::CreateAnimInstanceProxy()
{
    return new FTideAnimProxy(this);
}
void UTideAnimation::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
    delete InProxy;
}
void UTideAnimation::SetSamples(UAnimSequence* From,float FromTime,UAnimSequence* To,float ToTime,float Weight,UAnimSequence* Upper,float GuardWeight)
{
    auto& Snapshot=GetProxyOnGameThread<FTideAnimProxy>();
    Snapshot.Arms=Upper;Snapshot.Cover=GuardWeight;
    Snapshot.First=From;
    Snapshot.Second=To;
    Snapshot.FirstTime=FMath::Clamp(FromTime,0.f,From->GetPlayLength());
    Snapshot.SecondTime=FMath::Clamp(ToTime,0.f,To->GetPlayLength());
    Snapshot.Alpha=FMath::Clamp(Weight,0.f,1.f);
}
uint32 UTideAnimation::Evaluations() const
{
    return GetProxyOnGameThread<FTideAnimProxy>().Evaluated;
}
