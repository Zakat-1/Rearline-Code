#pragma once
#include "CoreMinimal.h"

// RUV2 records written by Tools/PackRiders.py.
struct FBoundPoint {
    float Record[2][6],Blend;
    uint32 Bone[2];
    float UV[2],Tangent[4];

    // CJ's head section extends down to the sternum. Restore its common bind
    // position before distributing the collar between the chest and head.
    void BindCollar(){
        if(Bone[0]>1)return;
        const float* R=Record[0];
        constexpr float Length=.5253761f,C=.524f/Length,S=.038f/Length;
        const float X=Bone[0]?R[0]:-.007f+C*R[0]-.038f*R[2];
        const float Z=Bone[0]?1.662f+R[2]:.936f+S*R[0]+.524f*R[2];
        if(Z>1.65f)return;
        const float Y=R[1],NX=Bone[0]?R[3]:C*R[3]-S*R[5],NY=R[4],NZ=Bone[0]?R[5]:S*R[3]+C*R[5];
        // Keep the mandible with the skull even where it is level with the
        // throat. Round the tip below the lip without moving lips or teeth.
        const float Jaw=FMath::SmoothStep(.042f,.089f,X)*FMath::SmoothStep(1.551f,1.576f,Z);
        const float Tip=Jaw*(1.f-FMath::SmoothStep(1.580f,1.610f,Z));
        const float T=FMath::Max(Jaw,FMath::SmoothStep(1.525f,1.625f,Z));
        // Ease the trapezius in under the shirt. Fade to zero before the
        // hairline and jaw to preserve the outline of the skull.
        const float Collar=FMath::SmoothStep(1.46f,1.535f,Z)*(1.f-FMath::SmoothStep(1.55f,1.645f,Z));
        const float Back=1.f-FMath::SmoothStep(-.09f,-.015f,X);
        const float Base=X+Back*Collar*.026f;
        const float Width=Y*(1.f-.13f*Collar);
        const float Chest[]={C*(Base+.007f)+S*(Z-.936f),Width,(-S*(Base+.007f)+C*(Z-.936f))/Length,C*NX+S*NZ,NY,-S*NX+C*NZ};
        const float Head[]={Base-.007f*Tip,Width,Z-1.662f+.007f*Tip,NX,NY,NZ};
        if(Bone[0]!=(T>.5f?1u:0u)){
            const float TX=Tangent[0],TZ=Tangent[2];
            Tangent[0]=C*TX+(Bone[0]?S:-S)*TZ;
            Tangent[2]=C*TZ+(Bone[0]?-S:S)*TX;
        }
        const int32 H=T>.5f?0:1;
        Bone[H]=1;Bone[1-H]=0;
        FMemory::Memcpy(Record[H],Head,sizeof(Head));
        FMemory::Memcpy(Record[1-H],Chest,sizeof(Chest));
        Blend=H?T:1.f-T;
    }
};
static_assert(sizeof(FBoundPoint)==84);
