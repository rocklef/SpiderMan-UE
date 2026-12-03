// Bone names: the code is written against the SpiderRig skeleton (hips, spine1, upperArm_L, thigh_L, index1_L ...).
// Resolve() maps such a name onto whatever skeleton the suit uses — itself when the bone exists, else its Mixamo
// equivalent (the Brand New Day suit: "mixamorig:LeftArm_08" imported as "mixamorig_LeftArm_08"). Rig-only helper
// bones (deltoid, glute, forearmTwist) have no equivalent and resolve to NAME_None.
#pragma once

#include "CoreMinimal.h"

struct FReferenceSkeleton;

namespace SpiderBones
{
	FName Resolve(const FReferenceSkeleton& Ref, FName SpiderRigName);
}
