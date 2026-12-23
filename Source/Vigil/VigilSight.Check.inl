static bool CheckSight(FString& Error)
{
	for (FName Hero:{FName(TEXT("toxotes")),FName(TEXT("kandelaptes"))})
	{
		FRange R(Hero,7);
		auto& P=R.Hero(); auto& First=R.Foe();
		First.PrevX=First.X=-.65f;
		auto& Next=R.Target(.65f,7);
		if (Sight(R.S,P,20,7)!=&First)
		{
			Error=TEXT("Free aim retains the first target at equal distance");
			return false;
		}
		if (Hero==TEXT("toxotes"))
		{
			FRange PulseTest(Hero,6);
			auto& Archer=PulseTest.Hero();
			auto& Enemy=PulseTest.Foe();
			Enemy.X=Enemy.PrevX=-.65f;
			PulseTest.Target(.65f,6);
			Archer.Fervour=80;
			PulseTest.Send(Button::SkillR);
			PulseTest.AdvanceTicks(Archer.Windup+1);
			const auto* HitEvent=PulseTest.Event(TEXT("hit"),TEXT("rain"));
			if (!HitEvent || HitEvent->Target!=Enemy.Id || HitEvent->X!=Enemy.X || FMath::Abs(HitEvent->Dx)>.001f)
			{
				Error=TEXT("A centred rain pulse on a stationary target has no lateral reconstruction error");
				return false;
			}
		}
		P.Input.LockId=Next.Id;
		if (Sight(R.S,P,20,7)!=&Next)
		{
			Error=TEXT("A player lock overrides free aim on an equal-distance pair");
			return false;
		}
		First.PrevX=First.X=Next.PrevX=Next.X=0;
		First.PrevZ=First.Z=14; Next.PrevZ=Next.Z=12;
		P.Input.LockId=0;
		if (Sight(R.S,P,12,12))
		{
			Error=TEXT("Free aim excludes the centre at exactly maximum distance");
			return false;
		}
		const bool Bow=Hero==TEXT("toxotes");
		const float Range=Bow ? 20.f : 12.f;
		P.Z=P.PrevZ=-Range*.5f;
		Next.Z=Next.PrevZ=P.Z+Range+.4f;
		P.Fervour=100;
		R.Send(Bow ? Button::SkillR : Button::SkillQ,0,0,Next.Id);
		R.AdvanceTicks(P.Windup);
		const auto* Area=R.S.Fields.FindByPredicate([Bow](const FVigilField& Field){
			return Field.Kind==(Bow ? TEXT("rain") : TEXT("oil"));
		});
		if (!Area || FMath::Abs(Area->Z-P.Z-Range)>.001f || FMath::Abs(Area->X)>.001f)
		{
			Error=TEXT("Locking the target rim keeps the rain or oil centre within cast range");
			return false;
		}
	}
	return true;
}
