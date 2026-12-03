D = 'C:/Users/ASUS/spiderbench-ue/Source/Spiderbench/'


def edit(path, pairs):
    s = open(D + path, encoding='utf-8').read()
    for old, new in pairs:
        assert old in s, (path, old[:100])
        s = s.replace(old, new, 1)
    open(D + path, 'w', encoding='utf-8').write(s)


# ---------------------------------------------------------------- header
h = open(D + 'SpiderCharacter.h', encoding='utf-8').read()
import re
m = re.search(r'UPROPERTY\(VisibleAnywhere\) TObjectPtr<UStaticMeshComponent> WebLine;\s*\n\s*UPROPERTY\(VisibleAnywhere\) TObjectPtr<UStaticMeshComponent> WebLineLeft;', h)
assert m, 'web members'
h = h.replace(m.group(0), """UPROPERTY(VisibleAnywhere) TObjectPtr<USplineMeshComponent> WebLine;       // the web strands (spline meshes: curved,
	UPROPERTY(VisibleAnywhere) TObjectPtr<USplineMeshComponent> WebLineLeft;   // a little slack sag, M_Web fibre material)""")
h = h.replace('class UCameraComponent;\n', 'class UCameraComponent;\nclass USplineMeshComponent;\n', 1)
h = h.replace("""	float MxAirT = 0.f, MxMinVz = 0.f, MxLandT = 99.f;
	bool MxJumped = false;
	FName MxLandClip = NAME_None;""", """	float MxAirT = 0.f, MxMinVz = 0.f, MxLandT = 99.f, MxLandStart = 0.f, MxSwingT = 0.f, MxSwingEntryEnd = 0.f, MxTierT = 0.f;
	bool MxJumped = false;
	int32 MxTier = 0;   // ground loco: 0 idle, 1 walk, 2 jog, 3 sprint (hysteresis + minimum hold)
	FName MxLandClip = NAME_None, MxSwingEntry = NAME_None;""")
open(D + 'SpiderCharacter.h', 'w', encoding='utf-8').write(h)

# ---------------------------------------------------------------- web components
s = open(D + 'SpiderCharacter.cpp', encoding='utf-8').read()
s = s.replace('#include "SpiderBones.h"\n', '#include "SpiderBones.h"\n#include "Components/SplineMeshComponent.h"\n#include "Materials/MaterialInstanceDynamic.h"\n', 1)
for side in ('WebLine', 'WebLineLeft'):
    old = """	%s = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("%s"));""" % (side, side)
    assert old in s, old
    s = s.replace(old, """	%s = CreateDefaultSubobject<USplineMeshComponent>(TEXT("%s"));
	%s->SetMobility(EComponentMobility::Movable);
	%s->SetForwardAxis(ESplineMeshAxis::Z);""" % (side, side, side, side), 1)
    old2 = """	if (ShapeMat.Succeeded()) %s->SetMaterial(0, ShapeMat.Object);""" % side
    assert old2 in s, old2
    s = s.replace(old2, """	if (WebMat.Succeeded()) %s->SetMaterial(0, WebMat.Object); else if (ShapeMat.Succeeded()) %s->SetMaterial(0, ShapeMat.Object);""" % (side, side), 1)
old = """	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));"""
assert old in s
s = s.replace(old, old + """
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WebMat(TEXT("/Game/FX/M_Web.M_Web"));   // Tools/make_web_material.py""", 1)

# draw: a curved strand with slack sag (Hermite: tangents D +- 4 * sag gives a mid-span drop of 'sag')
old = """	auto Draw = [](UStaticMeshComponent* Line, const FVector& From, const FVector& To, float Thick)
	{
		if (!Line) return;
		const FVector D = To - From;
		const float Len = D.Size();
		if (Len < 1.f) { Line->SetVisibility(false); return; }
		Line->SetWorldLocationAndRotation((From + To) * 0.5f, FRotationMatrix::MakeFromZ(D / Len).Rotator());
		Line->SetWorldScale3D(FVector(Thick, Thick, Len / 100.f));
		Line->SetVisibility(true);
	};"""
assert old in s
s = s.replace(old, """	// a web strand: thin (cm), curved by its slack (mid-span sag in cm), fibre spiral scaled to its length
	auto Strand = [](USplineMeshComponent* Line, const FVector& From, const FVector& To, float ThickCm, float SagCm)
	{
		if (!Line) return;
		const FVector D = To - From;
		const float Len = D.Size();
		if (Len < 1.f) { Line->SetVisibility(false); return; }
		Line->SetWorldLocationAndRotation(From, FRotator::ZeroRotator);
		const FVector Drop(0.f, 0.f, -4.f * SagCm);
		Line->SetStartAndEnd(FVector::ZeroVector, D + Drop, D, D - Drop, false);
		const float Sc = ThickCm / 100.f;   // the engine cylinder is 100 cm across
		Line->SetStartScale(FVector2D(Sc, Sc), false);
		Line->SetEndScale(FVector2D(Sc * 0.75f, Sc * 0.75f), false);
		Line->UpdateMesh();
		UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Line->GetMaterial(0));
		if (!MID) MID = Line->CreateDynamicMaterialInstance(0);
		if (MID) MID->SetScalarParameterValue(TEXT("Tiles"), Len / 9.f);   // one fibre twist every ~9 cm
		Line->SetVisibility(true);
	};
	auto Draw = [&Strand](USplineMeshComponent* Line, const FVector& From, const FVector& To, float Thick) { Strand(Line, From, To, Thick, 0.f); };""", 1)
# zip webs: ~1 cm taut strands
s = s.replace("""			Draw(WebLine, HandLocation(true), Z.TargetCm, 0.026f);""", """			Draw(WebLine, HandLocation(true), Z.TargetCm, 1.0f);""", 1)
s = s.replace("""			Draw(WebLine, HandLocation(true), Z.AnchorRCm, 0.026f);
			Draw(WebLineLeft, HandLocation(false), Z.AnchorLCm, 0.026f);""", """			Draw(WebLine, HandLocation(true), Z.AnchorRCm, 0.9f);
			Draw(WebLineLeft, HandLocation(false), Z.AnchorLCm, 0.9f);""", 1)
old = """		// thicker while it shoots and when the strand loads up
		const float Thick = 0.028f + 0.02f * (1.f - WebOut) + 0.012f * S.Tension;
		Draw(WebLine, Hand, FMath::Lerp(Hand, S.AnchorCm, FMath::InterpEaseOut(0.f, 1.f, WebOut, 2.f)), Thick);"""
assert old in s
s = s.replace(old, """		// shooting: the tip flies out with a loose wave of slack; attached: taut under load, a slight sag when it eases
		const FVector Tip = FMath::Lerp(Hand, S.AnchorCm, FMath::InterpEaseOut(0.f, 1.f, WebOut, 2.f));
		const float Len = FVector::Dist(Hand, Tip);
		const float Sag = Len * (0.05f * (1.f - WebOut) + 0.02f * (1.f - FMath::Clamp(S.Tension, 0.f, 1.f)));
		Strand(WebLine, Hand, Tip, 1.1f - 0.25f * S.Tension, Sag);""", 1)
old = """	Draw(WebLine, FMath::Lerp(Hand, RetractAnchor, FMath::InterpEaseIn(0.f, 1.f, K, 2.f)), RetractAnchor, 0.022f * (1.f - K) + 0.006f);"""
assert old in s
s = s.replace(old, """	// released: the loose strand drops slack and whips back to its anchor
	const FVector Loose = FMath::Lerp(Hand, RetractAnchor, FMath::InterpEaseIn(0.f, 1.f, K, 2.f));
	Strand(WebLine, Loose, RetractAnchor, 0.9f * (1.f - K) + 0.3f, FVector::Dist(Loose, RetractAnchor) * 0.12f * (1.f - K));""", 1)

# ---------------------------------------------------------------- animation state machine
a = s.index("void ASpiderCharacter::UpdateMixamoAnimation(float DeltaTime)")
b = s.index("\n}\n", a) + 3
s = s[:a] + '''void ASpiderCharacter::UpdateMixamoAnimation(float DeltaTime)
{
	// one clip per state, each take only for its moment, minimum times against flicker (gamedev skills: animation state
	// machine). Your Mixamo takes: Start Swinging / Run And Swing = swing entries (once, then the swing pose is held),
	// Jumping = the hard landing (from its crouch). Quaternius UAL (CC0): idle, walk, jog, sprint, jump start / loop / land,
	// roll, crouch.
	USpiderMovementComponent* SM = GetSpiderMovement();
	const float Hs = GetVelocity().Size2D() / M, Vz = GetVelocity().Z / M;
	auto Len = [this](const TCHAR* N) { const UAnimSequence* A = Clip(FName(N)); return A ? A->GetPlayLength() : 0.f; };

	if (SM->IsSwinging())
	{
		if (MxSwingT <= 0.f)
		{   // entry: diving out of a fast run -> the dive part of Run And Swing; otherwise Start Swinging
			const bool bDive = Hs > 9.f && Clip(FName("mxRun"));
			MxSwingEntry = bDive ? FName("mxRun") : FName("mxSwing");
			const float L = Len(bDive ? TEXT("mxRun") : TEXT("mxSwing"));
			PlayClip(MxSwingEntry, false, 1.f, 0.12f, bDive ? L * 0.22f : 0.f);
			MxSwingEntryEnd = bDive ? L * 0.23f : L * 0.9f;
		}
		MxSwingT += DeltaTime;
		MxAirT = 0.f; MxJumped = false; MxMinVz = 0.f;
		if (MxSwingT < MxSwingEntryEnd) { PlayClip(MxSwingEntry, false, 1.f, 0.12f); return; }
		PlayClip(FName("mxSwing"), false, 0.f, 0.3f, Len(TEXT("mxSwing")) * 0.97f);   // hold the arms-up swing pose
		return;
	}
	MxSwingT = 0.f;
	if (SM->IsOnWall())
	{
		MxAirT = 0.f; MxJumped = false;
		if (GetVelocity().Size() / M > 2.f) PlayClip(FName("ualSprintLoop"), true, 1.2f, 0.15f);   // the wall run (body turned onto the wall)
		else PlayClip(FName("ualCrouchIdleLoop"), true, 1.f, 0.25f);                              // cling
		return;
	}
	const bool bAir = SM->IsFalling() || SM->IsZipping();
	if (bAir)
	{
		MxAirT += DeltaTime; MxMinVz = FMath::Min(MxMinVz, Vz);
		if (MxAirT <= DeltaTime + 1e-4f) MxJumped = Vz > 2.f && !SM->IsZipping();
		// a curb / step drop: stay on the ground clip for a moment instead of flashing the fall
		if (!MxJumped && !SM->IsZipping() && MxAirT < 0.15f) return;
		if (MxJumped && MxAirT < Len(TEXT("ualJumpStart")) * 0.8f) { PlayClip(FName("ualJumpStart"), false, 1.f, 0.08f); return; }
		PlayClip(FName("ualJumpLoop"), true, 1.f, 0.25f);
		return;
	}
	if (MxAirT > 0.25f)
	{   // landing: hard -> your Jumping take from its crouch landing; fast -> roll; else the landing clip
		MxLandStart = 0.f;
		if (MxMinVz < -18.f && Clip(FName("mxJump"))) { MxLandClip = FName("mxJump"); MxLandStart = Len(TEXT("mxJump")) * 0.38f; }
		else MxLandClip = Hs > 9.f ? FName("ualRoll") : FName("ualJumpLand");
		MxLandT = 0.f;
		PlayClip(MxLandClip, false, 1.f, 0.08f, MxLandStart);
	}
	MxAirT = 0.f; MxMinVz = 0.f; MxJumped = false;
	MxLandT += DeltaTime;
	if (!MxLandClip.IsNone() && Clip(MxLandClip) && MxLandStart + MxLandT < Clip(MxLandClip)->GetPlayLength() * 0.92f) { PlayClip(MxLandClip, false, 1.f, 0.08f); return; }
	MxLandClip = NAME_None;
	if (SM->IsPerched()) { PlayClip(FName("ualCrouchIdleLoop"), true, 1.f, 0.25f); return; }
	// ground loco tier with hysteresis and a minimum hold
	const int32 Want = Hs > (MxTier == 3 ? 8.f : 9.5f) ? 3 : Hs > (MxTier >= 2 ? 3.f : 3.8f) ? 2 : Hs > (MxTier >= 1 ? 0.3f : 0.6f) ? 1 : 0;
	MxTierT += DeltaTime;
	if (Want != MxTier && MxTierT > 0.2f) { MxTier = Want; MxTierT = 0.f; }
	switch (MxTier)
	{
	case 3: PlayClip(FName("ualSprintLoop"), true, FMath::Clamp(Hs / 10.f, 0.8f, 1.4f), 0.2f); return;
	case 2: PlayClip(FName("ualJogFwdLoop"), true, FMath::Clamp(Hs / 5.f, 0.75f, 1.4f), 0.2f); return;
	case 1: PlayClip(FName("ualWalkLoop"), true, FMath::Clamp(Hs / 1.6f, 0.6f, 1.6f), 0.25f); return;
	default: PlayClip(FName("ualIdleLoop"), true, 1.f, 0.3f); return;
	}
}
''' + s[b:]
open(D + 'SpiderCharacter.cpp', 'w', encoding='utf-8').write(s)
print('ok')
