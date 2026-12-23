// Ground-space reach is measured from the current root after footwork. Move
// directly to each active sample to prove that a preceding stride cannot mask
// short steel. The sentinel's hurt radius adds 65 cm to the tip.
static bool CheckSpear(FString& Error)
{
	const auto Fail=[&Error](const TCHAR* Message){ Error=Message; return false; };
	const auto& W=Weapon(TEXT("martim"));
	struct FContact
	{
		const FMove* Move;
		const TCHAR* Id;
		float Reach,Width,Step;
		int32 Windup,Active,Recovery;
	};
	const FContact Samples[]={
		{&W.Light[0],TEXT("thrust_1"),2.70f,.70f,.45f,11,5,16},
		{&W.Light[1],TEXT("thrust_2"),2.80f,.70f,.50f,10,5,16},
		{&W.Light[2],TEXT("sweep_3"),2.70f,170,.30f,16,7,23},
		{&W.Heavy,TEXT("heavy"),3.20f,1.10f,1.20f,25,7,29},
		{&W.Close,TEXT("guard_thrust"),2.70f,.70f,.45f,11,5,16}
	};
	for (const auto& C:Samples)
	{
		const auto& M=*C.Move;
		const bool Sweep=M.Id==TEXT("sweep_3");
		if (M.Id!=C.Id || M.Windup!=C.Windup || M.Active!=C.Active || M.Recovery!=C.Recovery ||
			M.Shape!=(Sweep ? TEXT("arc") : TEXT("line")) || M.Travel!=(Sweep ? 1 : 0) ||
			M.Reach!=C.Reach || M.Width!=C.Width || M.Step!=C.Step)
			return Fail(TEXT("Martim's original spear reach, stride, width and action ticks"));
		for (int32 Age=0;Age<M.Active;++Age)
		{
			const float Heading=Sweep ? (-85.f+Age*170.f/6)*Rad : 0.f;
			for (int32 Side:{-1,1})
			{
				FRange R(TEXT("martim"),12);
				auto& P=R.Hero();
				const float D=M.Reach+.65f+Side*.01f;
				auto& B=R.Target(D*FMath::Sin(Heading),D*FMath::Cos(Heading),TEXT("bronze_sentinel"));
				P.Act(R.S.Tick-M.Windup-Age,M.Id,M.Windup,M.Active,M.Recovery);
				Attack(R.S,P);
				Attack(R.S,P);
				const auto* E=R.Event(TEXT("hit"),M.Id);
				if (B.Radius!=.65f || P.X!=0 || P.Z!=0 || R.Count(TEXT("hit"))!=(Side<0 ? 1 : 0) ||
					(Side<0 && (!E || E->Target!=B.Id || B.Hp>=B.MaxHp)))
					return Fail(TEXT("Stationary spear contacts exactly once inside the extended blade and never beyond it"));
			}
		}
	}
	for (bool Shield:{false,true})
	{
		FRange R(TEXT("martim"),12);
		auto& P=R.Hero();
		auto& B=R.Target(0,3.4f,TEXT("bronze_sentinel"));
		if (Shield) B.Action=TEXT("locomotion");
		const auto& M=W.Light[1];
		P.Act(R.S.Tick-M.Windup+1,M.Id,M.Windup,M.Active,M.Recovery);
		Attack(R.S,P);
		if (R.Count(TEXT("hit"))) return Fail(TEXT("At 3.4 m the second thrust cannot contact before tick ten"));
		++R.S.Tick;
		Attack(R.S,P);
		const auto* E=R.Event(TEXT("hit"),M.Id);
		if (!E || E->Target!=B.Id || E->Damage!=(Shield ? 4 : 19) || P.Z!=0)
			return Fail(TEXT("Martim's stationary second thrust hits a Sentinel at 3.4 m and respects its shield"));
	}
	{
		FRange R(TEXT("martim"),12);
		auto& P=R.Hero();
		auto& B=R.Target(14.6f,3.51f,TEXT("bronze_sentinel"));
		P.X=P.PrevX=14.6f; P.Z=P.PrevZ=1.12f;
		P.Act(R.S.Tick-7,W.Heavy.Id,7,W.Heavy.Active,W.Heavy.Recovery);
		P.Charge=1;
		Attack(R.S,P);
		if (!R.S.Blocked(P.X,P.Z,B.X,B.Z) || B.Hp!=B.MaxHp || R.Count(TEXT("hit")))
			return Fail(TEXT("A fully charged spear cannot thrust through a side column"));
	}
	return true;
}
