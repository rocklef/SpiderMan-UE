#include "SpiderBones.h"
#include "ReferenceSkeleton.h"
#include "Misc/ScopeLock.h"

namespace
{
	// SpiderRig name (side-less, "_L" / "_R" handled below) -> Mixamo name with "Left" / "Right" as {S}
	const TMap<FString, FString>& Table()
	{
		static const TMap<FString, FString> T = {
			{ TEXT("hips"), TEXT("Hips") }, { TEXT("spine"), TEXT("Spine") }, { TEXT("spine1"), TEXT("Spine1") },
			{ TEXT("spine2"), TEXT("Spine2") }, { TEXT("neck"), TEXT("Neck") }, { TEXT("head"), TEXT("Head") },
			{ TEXT("shoulder"), TEXT("{S}Shoulder") }, { TEXT("upperArm"), TEXT("{S}Arm") }, { TEXT("forearm"), TEXT("{S}ForeArm") },
			{ TEXT("hand"), TEXT("{S}Hand") }, { TEXT("thigh"), TEXT("{S}UpLeg") }, { TEXT("shin"), TEXT("{S}Leg") },
			{ TEXT("foot"), TEXT("{S}Foot") }, { TEXT("toe"), TEXT("{S}ToeBase") },
		};
		return T;
	}

	// "mixamorig_LeftArm_08" / "mixamorig:LeftArm_08" -> "LeftArm"
	FString Core(FString N)
	{
		int32 C;
		if (N.FindLastChar(TEXT(':'), C)) N.RightChopInline(C + 1);
		N.RemoveFromStart(TEXT("mixamorig_"));
		int32 U;
		if (N.FindLastChar(TEXT('_'), U) && U + 1 < N.Len() && N.Mid(U + 1).IsNumeric()) N.LeftInline(U);
		return N;
	}

	FCriticalSection Lock;
	TMap<TPair<const FReferenceSkeleton*, FName>, FName> Cache;
}

FName SpiderBones::Resolve(const FReferenceSkeleton& Ref, FName Name)
{
	if (Ref.FindBoneIndex(Name) != INDEX_NONE) return Name;
	FScopeLock L(&Lock);
	const TPair<const FReferenceSkeleton*, FName> Key(&Ref, Name);
	if (const FName* Hit = Cache.Find(Key)) return *Hit;

	// "upperArm_L" -> part "upperArm", side Left; fingers "index2_R" -> "RightHandIndex2", "thumb1_L" -> "LeftHandThumb1"
	FString S = Name.ToString(), Part = S, Side;
	if (S.EndsWith(TEXT("_L")) || S.EndsWith(TEXT("_R")) || S.EndsWith(TEXT(".L")) || S.EndsWith(TEXT(".R")))
	{
		Side = S.EndsWith(TEXT("L")) ? TEXT("Left") : TEXT("Right");
		Part = S.LeftChop(2);
	}
	FString Want;
	if (const FString* M = Table().Find(Part)) Want = M->Replace(TEXT("{S}"), *Side);
	else
	{
		for (const TCHAR* F : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb") })
			if (Part.StartsWith(F) && Part.Len() == FCString::Strlen(F) + 1 && FChar::IsDigit(Part[Part.Len() - 1]))
			{
				FString Finger = F;
				Finger[0] = FChar::ToUpper(Finger[0]);
				Want = Side + TEXT("Hand") + Finger + Part.Right(1);
			}
	}
	FName Out = NAME_None;
	if (!Want.IsEmpty())
		for (int32 I = 0; I < Ref.GetNum(); ++I)
			if (Core(Ref.GetBoneName(I).ToString()) == Want) { Out = Ref.GetBoneName(I); break; }
	if (Out.IsNone())
	{   // UE4 mannequin naming (pelvis, spine_01, upperarm_l, calf_r, ball_l, index_02_r ...)
		static const TMap<FString, FString> UE4 = {
			{ TEXT("hips"), TEXT("pelvis") }, { TEXT("spine"), TEXT("spine_01") }, { TEXT("spine1"), TEXT("spine_02") },
			{ TEXT("spine2"), TEXT("spine_03") }, { TEXT("neck"), TEXT("neck_01") }, { TEXT("head"), TEXT("head") },
			{ TEXT("shoulder"), TEXT("clavicle_{s}") }, { TEXT("upperArm"), TEXT("upperarm_{s}") }, { TEXT("forearm"), TEXT("lowerarm_{s}") },
			{ TEXT("hand"), TEXT("hand_{s}") }, { TEXT("thigh"), TEXT("thigh_{s}") }, { TEXT("shin"), TEXT("calf_{s}") },
			{ TEXT("foot"), TEXT("foot_{s}") }, { TEXT("toe"), TEXT("ball_{s}") } };
		const FString s = Side.IsEmpty() ? FString() : Side.StartsWith(TEXT("L")) ? TEXT("l") : TEXT("r");
		FString W2;
		if (const FString* M = UE4.Find(Part)) W2 = M->Replace(TEXT("{s}"), *s);
		else
			for (const TCHAR* Fg : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb") })
				if (Part.StartsWith(Fg) && Part.Len() == FCString::Strlen(Fg) + 1 && FChar::IsDigit(Part[Part.Len() - 1]))
					W2 = FString::Printf(TEXT("%s_0%c_%s"), Fg, Part[Part.Len() - 1], *s);
		if (!W2.IsEmpty() && Ref.FindBoneIndex(FName(*W2)) != INDEX_NONE) Out = FName(*W2);
	}
	Cache.Add(Key, Out);
	return Out;
}
