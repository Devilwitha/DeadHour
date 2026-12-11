#include "DHFPAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"

namespace
{
	struct FDHFPAnimProxy : public FAnimInstanceProxy
	{
		explicit FDHFPAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

		TArray<FDHFPLayer, TInlineAllocator<8>> Layers;

		virtual void PreEvaluateAnimation(UAnimInstance* InAnimInstance) override
		{
			FAnimInstanceProxy::PreEvaluateAnimation(InAnimInstance);
			Layers = CastChecked<UDHFPAnimInstance>(InAnimInstance)->Layers;
		}

		static void Extract(const FDHFPLayer& L, FPoseContext& Ctx)
		{
			FAnimationPoseData Data(Ctx);
			const FAnimExtractContext Extract((double)L.Time, false, FDeltaTimeRecord(), L.bLoop);
			L.Seq->GetAnimationPose(Data, Extract);
		}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			// full poses are blended by weight; additive ones (the shot kicks) go on top
			TArray<const FDHFPLayer*, TInlineAllocator<8>> Full, Additive;
			float Total = 0.f;
			for (const FDHFPLayer& L : Layers)
			{
				if (L.Seq && L.Weight > ZERO_ANIMWEIGHT_THRESH)
				{
					if (L.Seq->IsValidAdditive())
					{
						Additive.Add(&L);
					}
					else
					{
						Full.Add(&L);
						Total += L.Weight;
					}
				}
			}
			if (Full.Num() == 0)
			{
				return false; // reference pose
			}
			if (Full.Num() == 1)
			{
				Extract(*Full[0], Output);
			}
			else
			{
				TArray<FPoseContext, TInlineAllocator<8>> Poses;
				Poses.Reserve(Full.Num());
				TArray<const FCompactPose*, TInlineAllocator<8>> PosePtrs;
				TArray<const FBlendedCurve*, TInlineAllocator<8>> CurvePtrs;
				TArray<const UE::Anim::FStackAttributeContainer*, TInlineAllocator<8>> AttrPtrs;
				TArray<float, TInlineAllocator<8>> Weights;
				for (const FDHFPLayer* L : Full)
				{
					FPoseContext& Ctx = Poses.Emplace_GetRef(this);
					Extract(*L, Ctx);
					Weights.Add(L->Weight / Total);
				}
				for (FPoseContext& Ctx : Poses)
				{
					PosePtrs.Add(&Ctx.Pose);
					CurvePtrs.Add(&Ctx.Curve);
					AttrPtrs.Add(&Ctx.CustomAttributes);
				}
				FAnimationPoseData Out(Output);
				FAnimationRuntime::BlendPosesTogetherIndirect(PosePtrs, CurvePtrs, AttrPtrs, Weights, Out);
			}
			for (const FDHFPLayer* L : Additive)
			{
				FPoseContext AddCtx(this, true);
				Extract(*L, AddCtx);
				FAnimationPoseData Out(Output);
				FAnimationPoseData AddData(AddCtx);
				FAnimationRuntime::AccumulateAdditivePose(Out, AddData, L->Weight, L->Seq->GetAdditiveAnimType());
			}
			Output.Pose.NormalizeRotations();
			return true;
		}
	};

	UAnimSequence* LoadSeq(const FString& Prefix, const TCHAR* Suffix)
	{
		const FString Name = Prefix.RightChop(Prefix.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromEnd) + 1) + Suffix;
		const FSoftObjectPath Path(Prefix + Suffix + TEXT(".") + Name);
		return Cast<UAnimSequence>(Path.TryLoad());
	}
}

FAnimInstanceProxy* UDHFPAnimInstance::CreateAnimInstanceProxy()
{
	return new FDHFPAnimProxy(this);
}

void UDHFPAnimInstance::SetAnimSet(const FString& Prefix)
{
	if (Prefix == LoadedPrefix)
	{
		return;
	}
	LoadedPrefix = Prefix;
	Idle = Walk = Sprint = Ads = Shot = AdsShot = Reload = Equip = Action = nullptr;
	ActionWeight = 0.f;
	if (Prefix.IsEmpty())
	{
		return;
	}
	Idle = LoadSeq(Prefix, TEXT("Idle"));
	Walk = LoadSeq(Prefix, TEXT("Walk"));
	Sprint = LoadSeq(Prefix, TEXT("Tactical_Sprint"));
	if (!Sprint) Sprint = LoadSeq(Prefix, TEXT("Run"));
	Ads = LoadSeq(Prefix, TEXT("Ironsight_Pose"));
	if (!Ads) Ads = LoadSeq(Prefix, TEXT("Ironsight"));
	Shot = LoadSeq(Prefix, TEXT("Shot"));
	AdsShot = LoadSeq(Prefix, TEXT("Ironsight_Shot"));
	Reload = LoadSeq(Prefix, TEXT("Reload"));
	Equip = LoadSeq(Prefix, TEXT("Equip"));
}

void UDHFPAnimInstance::PlayAction(UAnimSequence* Seq, float Rate, float BlendIn)
{
	if (!Seq)
	{
		return;
	}
	Action = Seq;
	ActionTime = 0.f;
	ActionEnd = 0.f;
	ActionRate = FMath::Max(0.05f, Rate);
	ActionBlendIn = BlendIn;
	if (BlendIn <= 0.f)
	{
		ActionWeight = 1.f;
	}
}

void UDHFPAnimInstance::PlayShot(bool bAds)
{
	if (Action && (Action == Reload || Action == Equip))
	{
		return;
	}
	// the hip holds the ironsight pose too, so its kick fits there as well
	PlayAction((bAds || Ads) && AdsShot ? AdsShot.Get() : Shot.Get(), 1.f, 0.f);
}

void UDHFPAnimInstance::PlayReload(float Duration)
{
	if (Reload)
	{
		PlayAction(Reload, Reload->GetPlayLength() / FMath::Max(0.2f, Duration), 0.12f);
	}
}

void UDHFPAnimInstance::PlayEquip()
{
	PlayAction(Equip, 1.4f, 0.f);
}

void UDHFPAnimInstance::PlayMelee(UAnimSequence* Base, UAnimSequence* Seq, float From, float To, float Duration)
{
	if (!Seq)
	{
		return;
	}
	MeleeBase = Base;
	MeleeLeft = Duration;
	MeleeTime = 0.f;
	const float Len = Seq->GetPlayLength();
	To = To > From ? FMath::Min(To, Len) : Len;
	From = FMath::Clamp(From, 0.f, FMath::Max(0.f, To - 0.05f));
	PlayAction(Seq, 1.f, 0.05f);
	ActionRate = FMath::Max(1e-5f, (To - From) / FMath::Max(0.1f, Duration));
	ActionTime = From;
	ActionEnd = To;
}

void UDHFPAnimInstance::StopMelee()
{
	MeleeBase = nullptr;
	MeleeLeft = 0.f;
	MeleeWeight = 0.f;
	if (ActionEnd > 0.f)
	{
		StopAction();
	}
}

void UDHFPAnimInstance::StopAction()
{
	Action = nullptr;
	ActionWeight = 0.f;
}

bool UDHFPAnimInstance::IsPureIronsight() const
{
	return (Ads || AdsAlpha > 0.99f) && SprintAlpha < 0.01f && ActionWeight < 0.01f;
}

float UDHFPAnimInstance::GetOwnPlacementAlpha() const
{
	const bool bPlaced = Action && Action != Shot && Action != AdsShot && !Action->IsValidAdditive();
	return FMath::Max3(FMath::Clamp(SprintAlpha, 0.f, 1.f), bPlaced ? ActionWeight : 0.f, MeleeBase ? MeleeWeight : 0.f);
}

void UDHFPAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	LoopTime += DeltaSeconds;
	WalkTime += DeltaSeconds * FMath::Lerp(0.8f, 1.15f, MoveAlpha);
	SprintTime += DeltaSeconds;
	// melee: the other set's idle comes in fast and stays for the swing
	if (MeleeBase)
	{
		MeleeTime += DeltaSeconds;
		MeleeLeft -= DeltaSeconds;
		MeleeWeight = FMath::Min(1.f, MeleeWeight + DeltaSeconds / 0.06f);
		if (MeleeLeft <= 0.f)
		{
			StopMelee();
		}
	}

	// one-shot: blend in, play, blend out over the last 0.15 s
	if (Action)
	{
		ActionTime += DeltaSeconds * ActionRate;
		const float Len = ActionEnd > 0.f ? ActionEnd : Action->GetPlayLength();
		const float Remaining = (Len - ActionTime) / ActionRate;
		if (ActionTime >= Len)
		{
			StopAction();
		}
		else
		{
			const float In = ActionBlendIn > 0.f ? FMath::Min(1.f, ActionWeight + DeltaSeconds / ActionBlendIn) : 1.f;
			const float OutW = (Action == Shot || Action == AdsShot) ? 1.f : FMath::Clamp(Remaining / 0.15f, 0.f, 1.f);
			ActionWeight = FMath::Min(In, OutW);
		}
	}

	Layers.Reset();
	if (!Idle)
	{
		return;
	}
	auto Add = [this](UAnimSequence* Seq, float Time, float Weight, bool bLoop)
	{
		if (Seq && Weight > 0.001f)
		{
			FDHFPLayer& L = Layers.AddDefaulted_GetRef();
			L.Seq = Seq;
			L.Time = bLoop ? FMath::Fmod(Time, FMath::Max(0.01f, Seq->GetPlayLength())) : FMath::Min(Time, Seq->GetPlayLength());
			L.Weight = Weight;
			L.bLoop = bLoop;
		}
	};
	const float FullAction0 = (Action && !Action->IsValidAdditive()) ? ActionWeight : 0.f;
	const float Melee = MeleeBase ? MeleeWeight : 0.f;
	// a melee swing takes over the arms, sprint included
	const float S = FMath::Clamp(SprintAlpha, 0.f, 1.f) * (1.f - Melee);
	const float FullAction = 1.f - (1.f - FullAction0) * (1.f - Melee);
	if (Ads)
	{
		// Hip and aiming share the ironsight pose: the character only moves the gun between the two places,
		// like most shooters do (the template idles hold the guns tilted up and at different heights).
		Add(Ads, LoopTime, (1.f - S) * (1.f - FullAction), true);
		Add(Sprint, SprintTime, S * (1.f - FullAction), true);
	}
	else
	{
		const float M = FMath::Clamp(MoveAlpha, 0.f, 1.f) * (Walk ? 1.f : 0.f);
		Add(Idle, LoopTime, (1.f - M) * (1.f - S) * (1.f - FullAction), true);
		Add(Walk, WalkTime, M * (1.f - S) * (1.f - FullAction), true);
		Add(Sprint, SprintTime, S * (1.f - FullAction), true);
	}
	Add(MeleeBase, MeleeTime, Melee * (1.f - FullAction0), true);
	Add(Action, ActionTime, ActionWeight, false);
}
