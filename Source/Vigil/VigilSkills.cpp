#include "VigilSkills.h"
#include "VigilEnemies.h"

namespace VigilCombat
{
const FVigilKit& Kit(FName Kind, FName WeaponSet)
{
	static const FVigilKit Martim = {
		140, 110, 2.2f, 5.4f, TEXT("Spear and round shield"), TEXT("Guard and thrust"),
		TEXT("Time your guard to stagger the attacker. Thrust from behind your shield."),
		{
			{TEXT("shield_rush"), TEXT("Shield Rush"), TEXT("Drive through the host behind your shield. Heavy enemies stop the rush."), 25, 5000},
			{TEXT("plant_standard"), TEXT("Plant the Standard"), TEXT("Raise a banner for 9 s. Allies nearby take 30% less damage and recover stamina faster."), 35, 14000},
			{TEXT("harvest"), TEXT("Harvest"), TEXT("Reap a circle of gold. Each kill restores 14 health, up to 56."), 80, 20000}
		}
	};
	static const FVigilKit Eudokia = {
		100, 120, 2.4f, 5.8f, TEXT("Composite bow"), TEXT("Take aim"),
		TEXT("Dodge at the last instant for a guaranteed critical shot. Aim up close to shove."),
		{
			{TEXT("roll_shot"), TEXT("Roll Shot"), TEXT("Roll 5 metres in your chosen direction, then loose three arrows."), 25, 4500},
			{TEXT("mark"), TEXT("Mark"), TEXT("Expose one target for 8 s. Everyone deals 25% more damage and the first hit is critical."), 30, 12000},
			{TEXT("rain"), TEXT("Rain on the Golden Horn"), TEXT("Rain down ten volleys of coloured glass over 3 s."), 80, 20000}
		}
	};
	static const FVigilKit Thekla = {
		110, 100, 2.f, 5.f, TEXT("Lamp staff"), TEXT("Raise a ward"),
		TEXT("A perfect ward bursts into five seeking shards. Sweep with the staff while warding."),
		{
			{TEXT("spill_oil"), TEXT("Spill Oil"), TEXT("Pour a slowing pool. Any flame ignites it for a burst and 5 s of fire."), 25, 6000},
			{TEXT("gold_leaf"), TEXT("Gold Leaf"), TEXT("Give an ally or yourself a 45-point shield. It bursts when broken or after 9 s."), 35, 12000},
			{TEXT("raise_dome"), TEXT("Raise the Dome"), TEXT("A glass dome blocks arrows, heals and protects the party, then shatters outward."), 80, 22000}
		}
	};
	static const FVigilKit Ragna = {
		165, 115, 2.f, 5.f, TEXT("Long axe"), TEXT("Brace the haft"),
		TEXT("Trade blows during a heavy cut to take less damage and gain fervour. Keep swinging."),
		{
			{TEXT("keel_splitter"), TEXT("Keel Splitter"), TEXT("Charge 4 metres with the axe held low, throwing enemies back."), 25, 5000},
			{TEXT("iron_oath"), TEXT("Iron Oath"), TEXT("Brace for 6 s. Take 35% less damage, resist interruption and regain health on weapon hits."), 35, 13000},
			{TEXT("shipbreaker"), TEXT("Shipbreaker"), TEXT("Slam the axe into the floor, sending three crushing waves of bronze ahead."), 80, 20000}
		}
	};
	static const FVigilKit Niketas = {
		115, 130, 2.7f, 6.1f, TEXT("Sabre and buckler"), TEXT("Parry"),
		TEXT("A perfect parry primes a fast critical riposte. The third cut draws blood."),
		{
			{TEXT("needle_step"), TEXT("Needle Step"), TEXT("Dart forward with the sabre extended. Evade blows during the lunge."), 20, 4000},
			{TEXT("mirror_guard"), TEXT("Mirror Guard"), TEXT("Parry from every direction and automatically counter the first blow."), 30, 9000},
			{TEXT("silk_cut"), TEXT("Silk Cut"), TEXT("Turn three times in a flurry of cuts. Each turn draws blood."), 80, 19000}
		}
	};
	static const FVigilKit Irene = {
		128, 105, 2.2f, 5.1f, TEXT("Bell mace and handbell"), TEXT("Cross guard"),
		TEXT("Every third blow rings the enemy. Rung enemies suffer 35% more stagger."),
		{
			{TEXT("peal"), TEXT("Peal"), TEXT("Ring every enemy in a wide cone. The sound pushes them back."), 25, 5000},
			{TEXT("vespers"), TEXT("Vespers"), TEXT("Heal nearby allies for 6 s. Fallen allies inside the circle rise after 3 s."), 40, 14000},
			{TEXT("great_bell"), TEXT("Great Bell"), TEXT("Three great tolls stagger the host and shatter gold around you."), 80, 22000}
		}
	};
	static const FVigilKit Yusuf = {
		105, 110, 2.35f, 5.55f, TEXT("Fire siphon"), TEXT("Focus the jet"),
		TEXT("Dodge to pressurise the next jet for 4 s. Follow brine with fire to stagger enemies with steam."),
		{
			{TEXT("brine"), TEXT("Brine"), TEXT("Douse and push back a cone of enemies. Wet foes move more slowly."), 20, 5000},
			{TEXT("flashpoint"), TEXT("Flashpoint"), TEXT("Ignite wet or burning foes within 12 metres. Water flashes into steam."), 35, 10000},
			{TEXT("wildfire"), TEXT("Wildfire"), TEXT("Steer a continuous jet of fire for 2.4 s. Turn to sweep the host."), 80, 21000}
		}
	};
	// Sets change the carried weapon, defence and Q. Copy the original
	// class record once so future E/R or base stat edits stay in sync.
	static const FVigilKit Mattock = []()
	{
		auto K=Martim;
		K.Weapon=TEXT("War mattock");
		K.Guard=TEXT("Brace the haft");
		K.Passive=TEXT("Wide cuts. Slam the floor to stagger a group. Shoulder Break launches lighter foes.");
		K.Skills[0]={TEXT("shoulder_break"),TEXT("Shoulder Break"),TEXT("Drive 3.5 metres and launch lighter enemies. Heavies stop the charge."),25,5000};
		return K;
	}();
	static const FVigilKit Crossbow = []()
	{
		auto K=Eudokia;
		K.Weapon=TEXT("Crossbow");
		K.Guard=TEXT("Brace to aim");
		K.Passive=TEXT("Heavy bolts. Aim to increase critical chance. Dodge after the latch clicks. Aim up close to strike with the stock.");
		K.Skills[0]={TEXT("pinning_roll"),TEXT("Pinning Roll"),TEXT("Roll 4 metres and fire one bolt. It pins an ordinary foe for 1.75 seconds."),25,4500};
		return K;
	}();
	static const FVigilKit Codex = []()
	{
		auto K=Thekla;
		K.Weapon=TEXT("Glass codex");
		K.Guard=TEXT("Fold a glass ward");
		K.Passive=TEXT("The third glyph and a fully charged spell ignite. A perfect ward returns five shards.");
		K.Skills[0]={TEXT("illuminate"),TEXT("Illuminated Page"),TEXT("Mark a page up to 12 metres away. After half a second it ignites enemies within 2.4 metres."),25,6000};
		return K;
	}();
	if (Kind == TEXT("martim") && WeaponSet == TEXT("mattock")) return Mattock;
	if (Kind == TEXT("toxotes") && WeaponSet == TEXT("crossbow")) return Crossbow;
	if (Kind == TEXT("kandelaptes") && WeaponSet == TEXT("codex")) return Codex;
	if (Kind == TEXT("toxotes")) return Eudokia;
	if (Kind == TEXT("kandelaptes")) return Thekla;
	if (Kind == TEXT("varangian")) return Ragna;
	if (Kind == TEXT("spatharios")) return Niketas;
	if (Kind == TEXT("melodos")) return Irene;
	if (Kind == TEXT("alchemist")) return Yusuf;
	return Martim;
}

int32 Cost(const FVigilBody& B, int32 Index)
{
	if (Index < 0 || Index >= 3) return MAX_int32;
	if (Index == 0 && B.Kind == TEXT("toxotes") && Detail::Talent(B, TEXT("light_roll"))) return 15;
	return Kit(B.Kind,B.Build.WeaponSet).Skills[Index].Cost;
}

namespace Detail
{
void Windlass(FVigilSim& S, const FVigilBody& B)
{
	auto& E=S.Emit(TEXT("impact"),B.Id);
	E.Move=TEXT("windlass"); E.Material=TEXT("wood"); E.Element=TEXT("bronze");
	E.X=B.X+.42f*FMath::Sin(B.Yaw); E.Z=B.Z+.42f*FMath::Cos(B.Yaw);
	E.Y=B.Y+1.f; E.Yaw=B.Yaw;
}

const FWeapon& Weapon(FName Kind, FName WeaponSet)
{
	// W, active, recovery, earliest dodge in ms. Then stamina, damage, stagger.
	static const FWeapon Spear = {
		{
			FMove(TEXT("thrust_1"),180,80,260,300,11,18,6).Line(2.7f,.7f,.45f),
			FMove(TEXT("thrust_2"),170,80,260,290,11,19,6).Line(2.8f,.7f,.5f),
			FMove(TEXT("sweep_3"),260,110,380,460,15,27,14).Arc(2.7f,170,1,.3f).At(1.05f)
		},
		FMove(TEXT("heavy"),420,120,480,640,24,36,28).Line(3.2f,1.1f,1.2f),
		FMove(TEXT("guard_thrust"),180,80,260,300,16,13.5f,6).Line(2.7f,.7f,.45f),
		.65f,150,.2f,false
	};
	static const FWeapon Bow = {
		{
			FMove(TEXT("shot_1"),240,40,250,280,8,14,4).Launch(TEXT("arrow"),44,.18f,26,.65f),
			FMove(TEXT("shot_2"),220,40,250,260,8,15,4).Launch(TEXT("arrow"),44,.18f,26,.65f),
			FMove(TEXT("shot_3"),320,40,360,400,12,12,7).Launch(TEXT("arrow"),48,.18f,26,.5f).Fan(2,3)
		},
		FMove(TEXT("loose"),420,40,420,560,22,40,26).Launch(TEXT("glass_arrow"),62,.24f,34,.35f).Charged(77.5f,2).Magic(TEXT("glass")),
		FMove(TEXT("shove"),160,80,280,260,12,10,20).Arc(1.7f,120).Shove(2.4f),
		.55f,0,1,true
	};
	static const FWeapon Staff = {
		{
			FMove(TEXT("ember_1"),280,50,280,340,9,16,6).Launch(TEXT("ember"),22,.3f,20,.45f).Burst(.9f,false).Home(40).Magic(TEXT("fire")),
			FMove(TEXT("ember_2"),260,50,280,320,9,16,6).Launch(TEXT("ember"),22,.3f,20,.45f).Burst(.9f,false).Home(40).Magic(TEXT("fire")),
			FMove(TEXT("ember_3"),380,50,420,480,14,26,14).Launch(TEXT("ember"),24,.4f,20,.3f).Burst(1.6f,true).Home(40).Magic(TEXT("fire"))
		},
		FMove(TEXT("great_fire"),480,60,520,700,26,48,34).Launch(TEXT("great_fire"),17,.55f,22).Charged(21.25f).Burst(3,true,9).Magic(TEXT("fire")),
		FMove(TEXT("staff_sweep"),220,110,320,360,14,14,24).Arc(2.3f,160,-1).Shove(2.8f).At(1),
		.5f,150,.2f,false
	};
	static const FWeapon Axe = {
		{
			FMove(TEXT("axe_1"),300,140,310,470,14,26,13).Arc(1.75f,128,1,.45f).At(1.05f),
			FMove(TEXT("axe_2"),270,120,320,420,13,27,14).Arc(1.78f,145,-1,.4f),
			FMove(TEXT("axe_3"),370,140,410,600,17,36,24).Arc(1.8f,95,0,.5f).At(.83f)
		},
		FMove(TEXT("axe_heavy"),520,170,520,790,28,48,38).Arc(1.85f,175,1,.65f),
		FMove(TEXT("haft_check"),190,90,310,310,12,11,21).Arc(1.12f,130,0,.2f).Shove(2.f),
		.53f,120,.45f,false
	};
	static const FWeapon Sabre = {
		{
			FMove(TEXT("sabre_1"),130,90,190,230,8,13,4).Arc(1.65f,110,-1,.35f),
			FMove(TEXT("sabre_2"),150,80,170,240,8,13,4).Arc(1.65f,125,1,.35f),
			FMove(TEXT("sabre_3"),200,100,240,340,10,18,9).Arc(1.7f,145,-1,.4f)
		},
		FMove(TEXT("sabre_heavy"),360,110,350,530,20,31,22).Line(1.9f,.85f,1.05f),
		FMove(TEXT("buckler_check"),130,70,220,230,9,9,14).Arc(1.12f,115,0,.18f).Shove(1.3f),
		.78f,125,.3f,false
	};
	static const FWeapon Mace = {
		{
			FMove(TEXT("mace_1"),210,100,270,340,11,18,10).Arc(1.5f,110,-1,.4f),
			FMove(TEXT("mace_2"),190,100,270,320,11,19,11).Arc(1.5f,130,1,.35f),
			FMove(TEXT("mace_3"),300,110,350,490,14,26,19).Arc(2.15f,150,0,.3f).Magic(TEXT("bronze"))
		},
		FMove(TEXT("mace_heavy"),450,130,430,670,25,34,32).Ring(2.4f).Magic(TEXT("bronze")),
		FMove(TEXT("bell_check"),180,80,260,280,12,11,19).Arc(1.12f,130,0,.17f).Shove(1.5f).Magic(TEXT("bronze")),
		.6f,140,.25f,false
	};
	static const FWeapon Siphon = {
		{
			FMove(TEXT("jet_1"),170,70,210,260,8,13,4).Launch(TEXT("fire_jet"),32,.27f,8,.65f).Magic(TEXT("fire")),
			FMove(TEXT("jet_2"),150,70,210,240,8,13,4).Launch(TEXT("fire_jet"),32,.27f,8,.65f).Magic(TEXT("fire")),
			FMove(TEXT("jet_3"),250,90,330,390,12,9,5).Launch(TEXT("fire_jet"),32,.27f,9,.45f).Fan(3,9).Burst(.35f,true).Magic(TEXT("fire"))
		},
		FMove(TEXT("fire_pot"),420,70,450,630,24,40,25).Launch(TEXT("fire_pot"),16,.39f,16,.25f).Charged(20).Burst(2.5f,true,11).Magic(TEXT("fire")),
		FMove(TEXT("stock_check"),180,100,260,300,12,12,16).Arc(1.12f,125,-1,.2f).Shove(2),
		.62f,0,1,true
	};
	static const FWeapon Mattock = {
		{
			FMove(TEXT("mattock_1"),300,150,300,480,13,23,14).Arc(1.75f,126,1,.40f).At(1.06f),
			FMove(TEXT("mattock_2"),280,150,300,460,13,24,16).Arc(1.78f,145,-1,.42f).At(1.02f),
			FMove(TEXT("mattock_3"),370,180,380,610,17,31,23).Arc(1.84f,156,1,.32f).At(.86f)
		},
		FMove(TEXT("mattock_heavy"),500,120,520,750,27,38,29).Line(1.85f,.9f,.65f).At(.48f),
		FMove(TEXT("mattock_check"),200,100,280,330,13,12,19).Arc(1.10f,95,0,.2f).Shove(1.6f),
		.54f,120,.30f,false
	};
	static const FWeapon Crossbow = {
		{
			FMove(TEXT("bolt_1"),200,30,570,520,11,24,10).Launch(TEXT("bolt"),54,.15f,28,.40f),
			FMove(TEXT("bolt_2"),180,30,550,480,11,25,10).Launch(TEXT("bolt"),54,.15f,28,.40f),
			FMove(TEXT("bolt_3"),250,30,600,580,14,31,16).Launch(TEXT("bolt"),58,.16f,28,.32f)
		},
		FMove(TEXT("quarrel"),400,50,700,800,25,48,33).Launch(TEXT("bolt"),64,.18f,35,.24f).Charged(80,2).Magic(TEXT("glass")),
		FMove(TEXT("stock_strike"),170,100,300,320,12,12,21).Arc(1.03f,115,0,.15f).Shove(2.25f),
		.33f,0,1,true
	};
	static const FWeapon Codex = {
		{
			FMove(TEXT("glyph_1"),220,50,270,300,8,13,5).Launch(TEXT("glass_script"),27,.20f,20,.54f).Home(22).Magic(TEXT("glass")),
			FMove(TEXT("glyph_2"),200,50,270,280,8,14,5).Launch(TEXT("glass_script"),27,.20f,20,.54f).Home(22).Magic(TEXT("glass")),
			FMove(TEXT("glyph_3"),300,50,330,430,12,22,13).Launch(TEXT("glass_script"),29,.24f,20,.42f).Charged(29,1).Burst(0,true).Magic(TEXT("glass"))
		},
		FMove(TEXT("palimpsest"),450,70,500,630,24,42,26).Launch(TEXT("glass_script"),24,.34f,23,.24f).Charged(32,2).Magic(TEXT("glass")),
		FMove(TEXT("folio_check"),220,100,280,370,13,14,21).Arc(1.35f,142).Shove(2.4f).Magic(TEXT("glass")),
		.45f,120,.15f,false
	};
	if (Kind == TEXT("martim") && WeaponSet == TEXT("mattock")) return Mattock;
	if (Kind == TEXT("toxotes") && WeaponSet == TEXT("crossbow")) return Crossbow;
	if (Kind == TEXT("kandelaptes") && WeaponSet == TEXT("codex")) return Codex;
	if (Kind == TEXT("toxotes")) return Bow;
	if (Kind == TEXT("kandelaptes")) return Staff;
	if (Kind == TEXT("varangian")) return Axe;
	if (Kind == TEXT("spatharios")) return Sabre;
	if (Kind == TEXT("melodos")) return Mace;
	if (Kind == TEXT("alchemist")) return Siphon;
	return Spear;
}

const FMove* MoveFor(const FVigilBody& B)
{
	const auto& W = Weapon(B.Kind,B.Build.WeaponSet);
	for (const auto& M : W.Light) if (M.Id == B.Action) return &M;
	if (W.Heavy.Id == B.Action || B.Action == TEXT("execute")) return &W.Heavy;
	if (W.Close.Id == B.Action) return &W.Close;
	static const FMove Specials[] = {
		FMove(TEXT("shield_rush"),0,520,180,0,0,30,45).Line(.43f,1.4f).Lunge(6.5f),
		FMove(TEXT("harvest"),650,120,500,0,0,120,60).Ring(5.5f).Magic(TEXT("light")),
		FMove(TEXT("roll_shot"),480,1,240,0,0,17,12).Launch(TEXT("arrow"),44,.18f,26).Fan(3,14),
		FMove(TEXT("shoulder_break"),200,270,330,0,0,26,40).Line(.75f,1.45f).Lunge(3.5f).Shove(3),
		FMove(TEXT("pinning_roll"),450,30,570,0,0,34,20).Launch(TEXT("bolt"),54,.16f,28),
		FMove(TEXT("keel_splitter"),210,350,340,0,0,42,40).Line(1.05f,1.65f).Lunge(4).Shove(2.4f),
		FMove(TEXT("needle_step"),90,260,230,0,0,30,16).Line(1.35f,.92f).Lunge(4),
		FMove(TEXT("peal"),250,120,300,0,0,25,38).Arc(7,90).Shove(1.6f).Magic(TEXT("bronze")),
		FMove(TEXT("brine"),230,130,250,0,0,18,19).Arc(7,85).Shove(2.f).Magic(TEXT("water")),
	};
	for (const auto& M : Specials) if (M.Id == B.Action) return &M;
	return nullptr;
}

FVigilBody* Sight(FVigilSim& S, const FVigilBody& P, float Range, float Degrees)
{
	FVigilBody* Best = nullptr;
	float Nearest = Range;
	// The first bow and staff kept the first equally near target. Free aim
	// stops at the centre range. An explicit lock can still reach its rim.
	const bool Classic=P.Build.WeaponSet.IsNone() && (P.Kind==TEXT("toxotes") || P.Kind==TEXT("kandelaptes"));
	for (auto& B : S.Bodies)
	{
		if (B.IsHero() || !Available(B) || Dist(P,B) > Range+B.Radius || S.Blocked(P.X,P.Z,B.X,B.Z)) continue;
		if (B.Id == P.Input.LockId) return &B;
		const float D = Dist(P,B);
		if ((D<Nearest || (!Classic && D==Nearest)) && FMath::Abs(Delta(Yaw(P,B)-P.Input.Aim))<=Degrees*Rad)
		{
			Best = &B;
			Nearest = D;
		}
	}
	return Best;
}

static FVigilBody* Friend(FVigilSim& S, const FVigilBody& P, const FVigilBody& From, int32 Skip=0)
{
	FVigilBody* Best = nullptr;
	float Nearest = MAX_flt;
	for (auto& B : S.Bodies)
	{
		if (!B.IsHero() || !B.Live() || Skip == B.Id || Dist(P,B)>18 || S.Blocked(P.X,P.Z,B.X,B.Z)) continue;
		if (!Skip && B.Id == P.Input.LockId) return &B;
		if (!Skip && (B.Id == P.Id || !Facing(P,B,35))) continue;
		const float D = Dist(From,B);
		if (D < Nearest) { Best = &B; Nearest = D; }
	}
	return Best;
}

static void Mark(FVigilSim& S, const FVigilBody& P, FVigilBody& B)
{
	B.Combat.Marked = S.Tick + (Talent(P,TEXT("long_mark")) ? 720 : 480);
	B.Combat.Marker = P.Id;
	B.Combat.bFirstCrit = true;
	B.Conditions |= VigilCondition::Marked;
}

void PassMark(FVigilSim& S, const FVigilBody& B)
{
	const auto* P = S.Find(B.Combat.Marker);
	if (!P || B.Combat.Marked <= S.Tick || !Talent(*P,TEXT("pass_on"))) return;
	FVigilBody* Best = nullptr;
	float Nearest = 12;
	for (auto& E : S.Bodies)
	{
		if (E.IsHero() || !Available(E) || E.Combat.Marked > S.Tick) continue;
		const float D = Dist(B,E);
		if (D < Nearest) { Best = &E; Nearest = D; }
	}
	if (Best) Mark(S,*P,*Best);
}

static void Cover(FVigilSim& S, const FVigilBody& P, FVigilBody& B)
{
	if (B.Combat.LeafOwner) EndLeaf(S,B,false);
	B.Combat.LeafOwner = P.Id;
	B.Combat.LeafCast = S.Tick;
	B.Combat.LeafUntil = S.Tick + 540;
	B.Combat.LeafShield = Talent(P,TEXT("thick_leaf")) ? 59.f : 45.f;
	B.Shield += B.Combat.LeafShield;
	B.Conditions |= VigilCondition::Leafed | VigilCondition::Shielded;
	auto& E = S.Emit(TEXT("leaf"),P.Id,B.Id);
	E.On = true;
	E.X = B.X; E.Z = B.Z;
}

void EndLeaf(FVigilSim& S, FVigilBody& B, bool Explode, bool Saved)
{
	auto& C = B.Combat;
	if (!C.LeafOwner) return;
	auto* P = S.Find(C.LeafOwner);
	auto& E = S.Emit(TEXT("leaf"),C.LeafOwner,B.Id);
	E.On = false; E.Broken = Explode;
	E.X = B.X; E.Z = B.Z;
	C.LeafOwner = C.LeafUntil = 0;
	B.Shield = FMath::Max(0.f,B.Shield-C.LeafShield);
	C.LeafShield = 0;
	B.Conditions &= ~VigilCondition::Leafed;
	if (B.Shield <= 0) B.Conditions &= ~VigilCondition::Shielded;
	if (!Explode || !P) return;
	if (!Saved && Talent(*P,TEXT("warm_leaf"))) Heal(S,B,16.f);
	Pulse(S,*P,B.X,B.Z,3,TEXT("gold_leaf"),40,35,TEXT("light"),360,0,C.LeafCast);
}

void Burst(FVigilSim& S, float X, float Z, float Radius, FName Material, int32 By)
{
	auto& E = S.Emit(TEXT("impact"),By);
	E.X = X; E.Z = Z; E.Radius = Radius; E.Material = Material;
}

// Skill pulses are detached from melee. A distant pulse must never freeze
// or interrupt its caster, even when it goes off during their next attack.
void Pulse(FVigilSim& S, FVigilBody& P, float X, float Z, float Radius, FName Move,
	float Damage, float Stagger, FName Element, float Degrees, float Push, int32 Cast)
{
	bool bHit = false;
	for (auto& B : S.Bodies)
	{
		if (B.IsHero() || !Available(B) || Sq(B.X-X)+Sq(B.Z-Z) > Sq(Radius+B.Radius) ||
			S.Blocked(X,Z,B.X,B.Z)) continue;
		const float Angle = FMath::Atan2(B.X-X,B.Z-Z);
		if (Degrees < 360 && FMath::Abs(Delta(Angle-P.Yaw)) > .5f*Degrees*Rad) continue;
		if (Move == TEXT("flashpoint") && !B.Combat.Burning && !B.Combat.Soaked) continue;
		float Power = Damage;
		if (Move == TEXT("silk_cut") && P.Combat.LastPulse == 2 && B.Combat.Bleeding &&
			Talent(P,TEXT("scarlet_ribbon"))) Power *= 2;
		if (Move == TEXT("great_bell") && P.Combat.LastPulse == 0 && Talent(P,TEXT("fourth_bell")))
			Apply(S,B,TEXT("gilded"),P.Id);
		if (Move == TEXT("great_bell")) Apply(S,B,TEXT("rung"),P.Id);
		FImpact H{Move,Power,Stagger,Angle,Element};
		H.bRanged = true;
		H.SkillStart=Cast>=0 ? Cast : P.Action==Move ? P.Combat.SkillStart : 0;
		H.Push = Push;
		if (Connect(S,P,B,H).IsNone()) continue;
		bHit = true;
		if (Move == TEXT("gold_leaf") && Talent(P,TEXT("gild_burst"))) Apply(S,B,TEXT("gilded"),P.Id);
		if (Move == TEXT("raise_dome") && Talent(P,TEXT("kaleidoscope"))) Gain(P,6);
		if (Move == TEXT("spill_oil") || Move == TEXT("illuminate") || Move == TEXT("flashpoint") || Move == TEXT("wildfire"))
			Apply(S,B,TEXT("burning"),P.Id);
		if (Move == TEXT("silk_cut")) Apply(S,B,TEXT("bleeding"),P.Id);
	}
	if (bHit && Move == TEXT("wildfire") && Talent(P,TEXT("sun_fountain"))) Heal(S,P,2);
}

bool Cast(FVigilSim& S, FVigilBody& P, int32 Index)
{
	RefreshOil(P,S.Tick);
	const auto& Key = Kit(P.Kind,P.Build.WeaponSet).Skills[Index];
	const int32 Price = Cost(P,Index);
	if (P.Cooldowns[Index] > S.Tick || P.Fervour < Price) return false;
	const FName Id = Key.Id;
	P.Yaw = P.Input.Aim;
	const float Range = Id == TEXT("mark") ? 26.f : Id == TEXT("rain") ? 20.f :
		(Id == TEXT("spill_oil") || Id == TEXT("illuminate")) ? 12.f : 0.f;
	auto* Target = Range > 0 ? Sight(S,P,Range,12) : nullptr;
	if (Id == TEXT("mark") && !Target) return false;
	if (Id == TEXT("gold_leaf"))
	{
		Target = Friend(S,P,P);
		if (!Target) Target = &P;
	}
	auto& C = P.Combat;
	float Distance = Target ? Dist(P,*Target) : FMath::Min(Range,8.f);
	// A lock on the rim of a large target must not extend the cast centre.
	const bool ClassicTarget=Target && Range>0 && P.Build.WeaponSet.IsNone();
	const bool AtCentre=ClassicTarget && Distance<=Range;
	if (ClassicTarget) Distance=FMath::Min(Distance,Range);
	const float Angle = Target ? Yaw(P,*Target) : P.Yaw;
	if (Id == TEXT("illuminate"))
	{
		// A lock can be on the near edge of a large creature. Bound the
		// page's centre and stop an unaimed cast on this side of a pier.
		Distance=FMath::Min(Distance,Range);
		const float U=FMath::Sin(Angle), V=FMath::Cos(Angle);
		while (Distance>0 && S.Blocked(P.X,P.Z,P.X+Distance*U,P.Z+Distance*V))
			Distance=FMath::Max(0.f,Distance-.15f);
	}
	// Preserve an exact centre. Reconstructing it from yaw introduces an
	// arbitrary sideways impulse for a stationary victim under the rain.
	C.TX = AtCentre ? Target->X : P.X + Distance*FMath::Sin(Angle);
	C.TZ = AtCentre ? Target->Z : P.Z + Distance*FMath::Cos(Angle);
	S.Place(C.TX,C.TZ,.05f);
	Act(S,P,Id);
	if (const FMove* M = MoveFor(P))
	{
		P.Windup = M->Windup;
		P.Active = M->Active;
		P.Recovery = M->Recovery;
		if (Id == TEXT("roll_shot") || Id == TEXT("pinning_roll"))
		{
			const auto& I = P.Input;
			C.Steer = I.Mx || I.Mz ? FMath::Atan2(I.Mx,I.Mz) : P.Yaw+UE_PI;
			C.Grace = FMath::Max(C.Grace,S.Tick+17);
			P.Conditions |= VigilCondition::Invulnerable;
			if (Id == TEXT("pinning_roll")) C.LastDash=0;
			Advance(S,P,C.Steer,(Id == TEXT("pinning_roll") ? 4.f : 5.f)/P.Windup);
		}
	}
	else if (Id == TEXT("plant_standard"))
	{
		P.Windup = 25;
		Zone(S,P,TEXT("standard"),P.X,P.Z,Boon(P,TEXT("carry_standard")) ? 4.f : 5.f,540);
	}
	else if (Id == TEXT("mark"))
	{
		Mark(S,P,*Target);
		P.Windup = 25;
	}
	else if (Id == TEXT("gold_leaf"))
	{
		Cover(S,P,*Target);
		if (Talent(P,TEXT("twin_leaf")))
			if (auto* Other = Friend(S,P,*Target,Target->Id)) Cover(S,P,*Other);
		P.Windup = 25;
	}
	else if (Id == TEXT("illuminate"))
	{
		C.OilReady = P.Cooldowns[Index];
		P.Windup=14; P.Active=1; P.Recovery=23;
	}
	else if (Id == TEXT("spill_oil"))
	{
		C.OilReady = P.Cooldowns[Index];
		P.Windup=10; P.Active=1; P.Recovery=14;
	}
	else if (Id == TEXT("rain") || Id == TEXT("raise_dome"))
	{
		P.Windup=Id==TEXT("rain") ? 42 : 36; P.Active=1; P.Recovery=11;
	}
	else if (Id == TEXT("iron_oath")) { P.Windup=19; P.Active=1; P.Recovery=10; }
	else if (Id == TEXT("shipbreaker")) { P.Windup=44; P.Active=9; P.Recovery=31; }
	else if (Id == TEXT("mirror_guard")) { P.Windup=6; P.Active=Talent(P,TEXT("mirror_length")) ? 51 : 33; P.Recovery=11; }
	else if (Id == TEXT("silk_cut")) { P.Windup=16; P.Active=44; P.Recovery=17; }
	else if (Id == TEXT("vespers")) { P.Windup=24; P.Active=1; P.Recovery=13; }
	else if (Id == TEXT("great_bell")) { P.Windup=38; P.Active=1; P.Recovery=27; }
	else if (Id == TEXT("flashpoint")) { P.Windup=22; P.Active=1; P.Recovery=17; }
	else if (Id == TEXT("wildfire")) { P.Windup=28; P.Active=144; P.Recovery=19; }
	else { Act(S,P,TEXT("locomotion")); return false; }
	C.Spent = 0;
	P.Fervour -= Price;
	BeginSkill(S,P,Index);
	C.Buffered = P.Combo = 0;
	auto& E = S.Emit(TEXT("skill"),P.Id,Target ? Target->Id : 0);
	E.Kind = E.Move = Id; E.X = P.X; E.Z = P.Z; E.Yaw = P.Yaw;
	E.Tx = C.TX; E.Tz = C.TZ;
	return true;
}

void Sustain(FVigilSim& S, FVigilBody& P, int32 Age)
{
	auto& C = P.Combat;
	if (P.Action == TEXT("roll_shot") || P.Action == TEXT("pinning_roll"))
	{
		if (Age < P.Windup && P.Action == TEXT("pinning_roll") && C.LastDash!=Age)
		{
			C.LastDash=Age;
			Advance(S,P,C.Steer,4.f/P.Windup);
		}
		else if (Age < P.Windup && P.Action == TEXT("roll_shot")) Advance(S,P,C.Steer,5.f/P.Windup);
		P.Yaw = P.Input.Aim;
		return;
	}
	const int32 D = Age-P.Windup;
	if (D < 0 || D >= P.Active) return;
	if (P.Action == TEXT("needle_step") && D == 0)
	{
		C.Grace = FMath::Max(C.Grace,S.Tick+P.Active);
		P.Conditions |= VigilCondition::Invulnerable;
	}
	if (P.Action == TEXT("wildfire"))
	{
		P.Yaw = Delta(P.Yaw + FMath::Clamp(Delta(P.Input.Aim-P.Yaw),-6*Rad,6*Rad));
		if (D%12 || C.LastPulse == D/12) return;
		C.LastPulse = D/12;
		Pulse(S,P,P.X,P.Z,9,P.Action,14,5,TEXT("fire"),Talent(P,TEXT("sun_fountain")) ? 64.f : 40.f);
		FireAt(S,P.X+FMath::Sin(P.Yaw)*3,P.Z+FMath::Cos(P.Yaw)*3,1.5f);
		FireAt(S,P.X+FMath::Sin(P.Yaw)*7,P.Z+FMath::Cos(P.Yaw)*7,2.f);
	}
	else if (P.Action == TEXT("silk_cut"))
	{
		if (D%20 || C.LastPulse == D/20) return;
		C.LastPulse = D/20;
		const float R = Talent(P,TEXT("silk_sway")) ? 4.3f : 3.3f;
		Burst(S,P.X,P.Z,R,TEXT("gold"),P.Id);
		Pulse(S,P,P.X,P.Z,R,P.Action,41,17,TEXT("light"));
	}
	else if (D || C.bContacted || MoveFor(P)) return;
	else if (P.Action == TEXT("spill_oil")) Zone(S,P,TEXT("oil"),C.TX,C.TZ,3,600);
	else if (P.Action == TEXT("illuminate")) Zone(S,P,P.Action,C.TX,C.TZ,2.4f,30);
	else if (P.Action == TEXT("rain")) Zone(S,P,TEXT("rain"),C.TX,C.TZ,5,180);
	else if (P.Action == TEXT("raise_dome")) Zone(S,P,TEXT("dome"),P.X,P.Z,5,210);
	else if (P.Action == TEXT("iron_oath"))
	{
		C.OathUntil = S.Tick + (Talent(P,TEXT("long_oath")) ? 480 : 360);
		Burst(S,P.X,P.Z,1.3f,TEXT("bronze"),P.Id);
	}
	else if (P.Action == TEXT("shipbreaker"))
	{
		const FMove Wave = FMove(P.Action,1,1,1,0,0,61,55).Launch(TEXT("bronze_wave"),15,.89f,11)
			.Charged(15,32).Shove(1.8f).Magic(TEXT("bronze"));
		for (int32 I=-1; I<=1; ++I) EmitShot(S,P,Wave,P.Yaw+I*22*Rad,0,P.X,P.Z);
		Burst(S,P.X,P.Z,2.5f,TEXT("bronze"),P.Id);
	}
	else if (P.Action == TEXT("vespers")) Zone(S,P,TEXT("vespers"),P.X,P.Z,Talent(P,TEXT("wide_vespers")) ? 5.f : 4.f,360);
	else if (P.Action == TEXT("great_bell"))
		Zone(S,P,TEXT("great_bell"),P.X,P.Z,Talent(P,TEXT("broad_bell")) ? 10.f : 8.f,Talent(P,TEXT("fourth_bell")) ? 240 : 180);
	else if (P.Action == TEXT("flashpoint"))
	{
		const float R = Talent(P,TEXT("spark")) ? 15.f : 12.f;
		Pulse(S,P,P.X,P.Z,R,P.Action,52,25,TEXT("fire"));
		FireAt(S,P.X,P.Z,R);
		Burst(S,P.X,P.Z,R,TEXT("ash"),P.Id);
	}
	else return;
	C.bContacted = true;
	auto& E = S.Emit(TEXT("swing"),P.Id);
	E.Move = P.Action;
	if (P.Action == TEXT("iron_oath")) E.Power = (C.OathUntil-S.Tick)*Vigil::Dt;
	if (P.Action == TEXT("illuminate")) { E.Tx=C.TX; E.Tz=C.TZ; E.Radius=2.4f; E.Element=TEXT("glass"); }
	E.Weight = P.Action == TEXT("shipbreaker") || P.Action == TEXT("silk_cut") ? TEXT("heavy") : TEXT("light");
	E.X = P.X; E.Z = P.Z; E.Yaw = P.Yaw;
}

// Mark the pool before resolving any hits: burning a target may touch the
// very same pool (or kill it and add a new field). Never retain an element
// reference across that recursion.
static void Ignite(FVigilSim& S, int32 Index, bool Spread=true)
{
	const auto Pool = S.Fields[Index];
	if (Pool.Lit || Pool.Until <= S.Tick || Pool.Kind != TEXT("oil")) return;
	auto* P = S.Find(Pool.By);
	if (!P) return;
	S.Fields[Index].Lit = FMath::Max(1,S.Tick);
	S.Fields[Index].Until = S.Fields[Index].End = S.Tick+300;
	auto& E = S.Emit(TEXT("ignite"),P->Id);
	E.Id=Pool.Id; E.X=Pool.X; E.Z=Pool.Z; E.Radius=Pool.R;
	Pulse(S,*P,Pool.X,Pool.Z,Pool.R,TEXT("spill_oil"),30,40,TEXT("fire"),360,0,Pool.Combat.SkillStart);
	if (!Spread || !Talent(*P,TEXT("spread"))) return;
	int32 NextPool = -1;
	float Nearest = Sq(8.f);
	for (int32 I=0; I<S.Fields.Num(); ++I)
	{
		const auto& F = S.Fields[I];
		if (F.Kind != TEXT("oil") || F.Lit || F.Until <= S.Tick) continue;
		const float D = Sq(F.X-Pool.X)+Sq(F.Z-Pool.Z);
		if (D < Nearest) { NextPool = I; Nearest = D; }
	}
	if (NextPool >= 0) Ignite(S,NextPool,false);
}

// The codex can still take Spread without having to bring a second
// lamp-lighter. The extra flame never makes a second page or area pulse.
static void SpreadPage(FVigilSim& S, FVigilBody& P, const FVigilField& Page)
{
	int32 Pool=-1;
	float Best=Sq(8.f);
	for (int32 I=0; I<S.Fields.Num(); ++I)
	{
		const auto& F=S.Fields[I];
		if (F.Kind!=TEXT("oil") || F.Lit || F.Until<=S.Tick) continue;
		const float D=Sq(F.X-Page.X)+Sq(F.Z-Page.Z);
		if (D<Best && !S.Blocked(Page.X,Page.Z,F.X,F.Z)) { Pool=I; Best=D; }
	}
	if (Pool>=0) { Ignite(S,Pool,false); return; }
	FVigilBody* Next=nullptr;
	for (auto& B:S.Bodies)
	{
		if (B.IsHero() || !Available(B) || B.Combat.Burning || B.Combat.ExecutionOwner ||
			(B.Conditions&VigilCondition::Invulnerable)) continue;
		const float D=Sq(B.X-Page.X)+Sq(B.Z-Page.Z);
		if (D>Sq(Page.R+B.Radius) && D<Best && !S.Blocked(Page.X,Page.Z,B.X,B.Z)) { Next=&B; Best=D; }
	}
	if (Next) Apply(S,*Next,TEXT("burning"),P.Id);
}

void FireAt(FVigilSim& S, float X, float Z, float Radius)
{
	for (int32 I=0; I<S.Fields.Num(); ++I)
	{
		const auto& F = S.Fields[I];
		if (F.Kind == TEXT("oil") && !F.Lit && Sq(F.X-X)+Sq(F.Z-Z) <= Sq(F.R+Radius)) Ignite(S,I);
	}
}

void Zone(FVigilSim& S, const FVigilBody& Owner, FName Kind, float X, float Z, float R, int32 Life)
{
	const int32 Index = S.Fields.Num();
	auto& F = S.Fields.AddDefaulted_GetRef();
	F.Id=Kind==TEXT("wire") ? S.CueId() : S.Next++;
	F.By=Owner.Id; F.Kind=Kind; F.X=X; F.Z=Z; F.R=R;
	F.Start=S.Tick; F.End=F.Until=S.Tick+Life;
	F.Combat.bHostile=!Owner.IsHero();
	if (Owner.IsHero() && (Owner.Action==Kind || (Kind==TEXT("oil") && Owner.Action==TEXT("spill_oil")) ||
		(Kind==TEXT("dome") && Owner.Action==TEXT("raise_dome")))) F.Combat.SkillStart=Owner.Combat.SkillStart;
	if (Kind != TEXT("oil")) return;
	for (int32 I=0; I<Index; ++I)
	{
		const auto& Other = S.Fields[I];
		if (Other.Until <= S.Tick) continue;
		const bool Hot = Other.Kind == TEXT("fire") || (Other.Kind == TEXT("oil") && Other.Lit);
		const bool River = Other.Kind == TEXT("burning_river") && Other.Start <= S.Tick;
		if ((Hot && Sq(Other.X-X)+Sq(Other.Z-Z)<=Sq(Other.R+R)) ||
			(River && FMath::Abs(Other.Z-Z) <= Other.R+R))
		{
			Ignite(S,Index);
			return;
		}
	}
	for (const auto& B : S.Bodies)
		if (B.Live() && B.Combat.Burning && Sq(B.X-X)+Sq(B.Z-Z) <= Sq(R+B.Radius))
		{
			Ignite(S,Index);
			return;
		}
}

void Inside(FVigilSim& S, FVigilBody& B)
{
	auto& C = B.Combat;
	C.Slow = C.AuraSlow;
	C.AuraSlow = 0;
	C.bDome = false;
	if (C.Burning) FireAt(S,B.X,B.Z,B.Radius);
	if (C.LeafOwner)
	{
		if (S.Tick >= C.LeafUntil) EndLeaf(S,B,true);
		else B.Conditions |= VigilCondition::Leafed;
	}
	float Heat = 0;
	int32 Owner = 0;
	const bool Hero = B.IsHero();
	for (int32 I=0; I<S.Fields.Num(); ++I)
	{
		const auto F = S.Fields[I];
		if (S.Tick < F.Start || S.Tick >= F.Until) continue;
		if (F.Kind == TEXT("tide") || F.Kind == TEXT("burning_river"))
		{
			if (FMath::Abs(B.Z-F.Z) <= F.R)
			{
				if (F.Kind == TEXT("tide"))
				{
					if (!S.Original) Apply(S,B,TEXT("soaked"));
				}
				else Heat = FMath::Max(8.f,Heat);
			}
			continue;
		}
		if (F.Kind == TEXT("wire"))
		{
			if (Hero || B.IsBoss()) continue;
			const float DX=F.Tx-F.X, DZ=F.Tz-F.Z;
			const float Along=FMath::Clamp(((B.X-F.X)*DX+(B.Z-F.Z)*DZ)/FMath::Max(.00001f,Sq(DX)+Sq(DZ)),0.f,1.f);
			if (Sq(B.X-F.X-DX*Along)+Sq(B.Z-F.Z-DZ*Along)<Sq(F.R+B.Radius)) Pin(S,B,48);
			continue;
		}
		if (Sq(B.X-F.X)+Sq(B.Z-F.Z) > Sq(F.R)) continue;
		if (F.Kind == TEXT("fire") && F.Combat.bHostile == Hero)
		{
			Heat = Hero ? 8.f : 10.f;
			Owner = F.By;
		}
		if (Hero)
		{
			if (F.Kind == TEXT("dome")) C.bDome = true;
			if (F.Kind == TEXT("standard")) B.Conditions |= VigilCondition::Standard;
			continue;
		}
		if (F.Kind == TEXT("oil"))
		{
			if (!F.Lit) { C.Slow=FMath::Max(C.Slow,.3f); B.Conditions |= VigilCondition::Oiled; }
			// The same steam clock covers tides, weapons, oil and Scald.
			else if (!C.Burning) Apply(S,B,TEXT("burning"),F.By);
		}
		if (F.Kind == TEXT("caltrops")) C.Slow=FMath::Max(C.Slow,.45f);
		if (F.Kind == TEXT("rain"))
		{
			const auto* P = S.Find(F.By);
			if (P && Talent(*P,TEXT("downpour"))) C.Slow=FMath::Max(C.Slow,.45f);
		}
	}
	// In the first campaign tide bands are terrain, not expiring fields.
	// Even during the count-in a fighter on a river stays soaked. Resolve
	// that coat after oil, before checking the heat of other floor effects.
	if (S.Original && S.State==TEXT("drowned") && S.HazardTicks%1800<600)
		for (int32 J=0; J<2; ++J)
			if (FMath::Abs(B.Z-Rivers[(S.HazardTicks/1800+J)%4])<=.7f) Apply(S,B,TEXT("soaked"));
	if (Heat > 0 && S.Tick-C.LastPool >= Vigil::Rate)
	{
		C.LastPool = S.Tick;
		// Friendly ground fire is Ember Step. River fire and hostile
		// oath traps retain their ordinary hazard attribution.
		auto* Caster=S.Find(Owner);
		if (Caster && Caster->IsHero()) HurtByBoon(S,B,Heat,*Caster,TEXT("fire"));
		else Hurt(S,B,Heat,Caster,TEXT("fire"));
		if (C.Soaked) Apply(S,B,TEXT("burning"),Owner);
	}
}

static void ScheduleRivers(FVigilSim& S)
{
	const bool Fighting = S.Phase == TEXT("wave");
	const int32 Age = Fighting ? ++S.HazardTicks : S.HazardTicks;
	if (S.State == TEXT("drowned"))
	{
		const int32 Offset = Age % 1800;
		const bool Wet = Offset < 600;
		S.Flood = Wet ? .14f : 0.f;
		if (!Wet || !Fighting) return;
		if (Age == 1 || Offset == 0 || !S.Fields.ContainsByPredicate([](const FVigilField& F){return F.Kind==TEXT("tide");}))
		{
			for (int32 I=0; I<2; ++I)
			{
				auto& F = S.Fields.AddDefaulted_GetRef();
				F.Kind=TEXT("tide"); F.Id=S.CueId(); F.Z=Rivers[(Age/1800+I)%4]; F.R=.7f;
				F.Start=S.Tick; F.End=F.Until=S.Tick+600-Offset;
			}
		}
	}
	else if (S.State == TEXT("burning") && Fighting && Age >= 1080 && Age%1080 == 0)
	{
		auto& F = S.Fields.AddDefaulted_GetRef();
		F.Kind=TEXT("burning_river"); F.Id=S.Next++; F.Z=Rivers[(Age/1080)%4]; F.R=.7f;
		F.Warn=S.Tick; F.Start=S.Tick+90; F.End=F.Until=F.Start+240;
		auto& W = S.Warnings.AddDefaulted_GetRef();
		W.Id=F.Id; W.By=0; W.Tick=S.Tick; W.Lands=F.Start; W.AimLockTick=S.Tick;
		W.Move=F.Kind; W.Shape=TEXT("line"); W.X=-16; W.Z=F.Z; W.Yaw=.5f*UE_PI;
		W.Length=32; W.Width=1.4f; W.Red=true;
		auto& E=S.Emit(TEXT("telegraph"));
		E.Id=F.Id; E.Kind=E.Move=F.Kind; E.Z=F.Z; E.X=W.X; E.Yaw=W.Yaw;
	}
}

static bool OilPulseDue(const FVigilField& F, int32 Tick)
{
	return F.Kind==TEXT("oil") && F.Lit && F.Start<Tick && Tick<F.Until && (Tick-F.Lit+1)%Vigil::Rate==0;
}

static void PulseField(FVigilSim& S, const FVigilField& F, FVigilBody& P)
{
	const int32 Age = S.Tick-F.Start-1;
	if (Age < 0) return;
	if (F.Kind == TEXT("rain") && Age%18 == 0)
		Pulse(S,P,F.X,F.Z,F.R,F.Kind,24,9,TEXT("glass"),360,0,F.Combat.SkillStart);
	else if (F.Kind == TEXT("dome") && Age%60 == 0)
	{
		for (auto& B : S.Bodies)
			if (B.IsHero() && Sq(B.X-F.X)+Sq(B.Z-F.Z) <= Sq(F.R))
				Heal(S,B,6.f*FMath::Min(1.f,float(F.Until-S.Tick+1)/60.f));
	}
	else if (OilPulseDue(F,S.Tick))
	{
		for (auto& B : S.Bodies)
		{
			if (B.IsHero() || !Available(B) || B.Combat.ExecutionOwner || (B.Conditions&VigilCondition::Invulnerable) ||
				S.Tick<B.Combat.OilPulseReady || Sq(B.X-F.X)+Sq(B.Z-F.Z)>Sq(F.R)) continue;
			if (S.Original)
			{
				// The old field loop credited each lit pool individually.
				Hurt(S,B,16*P.Build.SkillDamage,&P,TEXT("fire"));
				continue;
			}
			// One oil pulse per victim per second, even across pools lit out of
			// phase. A simultaneous tie goes to the stronger cast then lower id.
			FVigilBody* Best=&P;
			int32 BestCast=F.Combat.SkillStart;
			for (const auto& Other:S.Fields)
			{
				if (Other.By==Best->Id || !OilPulseDue(Other,S.Tick) ||
					Sq(B.X-Other.X)+Sq(B.Z-Other.Z)>Sq(Other.R)) continue;
				auto* Owner=S.Find(Other.By);
				if (Owner && (Owner->Build.SkillDamage>Best->Build.SkillDamage ||
					(Owner->Build.SkillDamage==Best->Build.SkillDamage && Owner->Id<Best->Id)))
				{
					Best=Owner; BestCast=Other.Combat.SkillStart;
				}
			}
			B.Combat.OilPulseReady=S.Tick+Vigil::Rate;
			const bool Wet=B.Combat.Soaked && B.Combat.Soaked>=S.Tick;
			if (Hurt(S,B,16*Best->Build.SkillDamage,Best,TEXT("fire"))>0 && Wet)
				Backwash(S,*Best,TEXT("spill_oil"),BestCast);
		}
	}
	else if (F.Kind == TEXT("vespers"))
	{
		const bool Matins = Talent(P,TEXT("matins"));
		for (auto& B : S.Bodies)
		{
			if (!B.IsHero() || B.RungOut || B.Out || Sq(B.X-F.X)+Sq(B.Z-F.Z)>Sq(F.R)) continue;
			if (B.DownUntil)
			{
				Assist(S,B,1.f/(Matins ? 120.f : 180.f));
				if (Matins && B.Live()) { B.Shield += 28; B.Conditions |= VigilCondition::Shielded; }
			}
			else if (Age%60 == 0) Heal(S,B,Talent(P,TEXT("warm_bells")) ? 10.f : 7.f);
		}
	}
	else if (F.Kind == TEXT("great_bell") && Age%60 == 0)
	{
		Burst(S,F.X,F.Z,F.R,TEXT("bronze"),P.Id);
		P.Combat.LastPulse = Age/60;
		Pulse(S,P,F.X,F.Z,F.R,F.Kind,40,43,TEXT("bronze"),360,0,F.Combat.SkillStart);
	}
}
} // namespace Detail

void Calm(FVigilSim& S)
{
	S.Shots.Reset();
	if (S.Original && S.State==TEXT("burning") && S.HazardTicks>=1080)
	{
		// A warned or burning river cancelled by a clear counts as spent.
		const int32 Left=330-S.HazardTicks%1080;
		if (Left>0) S.HazardTicks+=Left;
	}
	for (const auto& W : S.Warnings)
		if (W.Move == TEXT("burning_river") && W.Lands > S.Tick) S.Emit(TEXT("telegraphEnd")).Id=W.Id;
	S.Fields.RemoveAll([](const FVigilField& F) {
		return F.Kind == TEXT("burning_river") || F.Kind == TEXT("tide") ||
			(F.Kind == TEXT("fire") && F.Combat.bHostile);
	});
	S.Warnings.RemoveAll([](const FVigilWarning& W){ return W.Move == TEXT("burning_river"); });
	for (auto& B : S.Bodies) if (B.IsHero())
	{
		B.Combat.Burning = B.Combat.Bleeding = 0;
		B.Conditions &= ~(VigilCondition::Burning|VigilCondition::Bleeding);
	}
}

void Fields(FVigilSim& S)
{
	using namespace Detail;
	FollowStandards(S);
	// Resolve terminal bursts before the field disappears. Copy each record:
	// the field's own damage may create another field during this tick.
	for (int32 I=S.Fields.Num()-1; I>=0; --I)
	{
		const auto F = S.Fields[I];
		if (F.Until > S.Tick) continue;
		S.Fields.RemoveAt(I,1,EAllowShrinking::No);
		if (F.Kind == TEXT("water_echo"))
		{
			if (F.Combat.bHostile) VigilEnemies::EchoPulse(S,F);
			else WaterEcho(S,F);
		}
		else if (F.Kind == TEXT("illuminate"))
		{
			if (F.Combat.bHostile) VigilEnemies::EchoPulse(S,F);
			else if (auto* P=S.Find(F.By); P && P->IsHero() && P->Live())
			{
				auto& E=S.Emit(TEXT("impact"),P->Id);
				E.Id=F.Id; E.Move=F.Kind; E.Material=TEXT("glass"); E.Element=TEXT("fire");
				E.X=F.X; E.Y=0; E.Z=F.Z; E.Radius=F.R;
				Pulse(S,*P,F.X,F.Z,F.R,F.Kind,32,20,TEXT("fire"),360,0,F.Combat.SkillStart);
				FireAt(S,F.X,F.Z,F.R);
				if (Talent(*P,TEXT("spread"))) SpreadPage(S,*P,F);
			}
		}
		else if (F.Kind == TEXT("dome"))
		{
			auto& E=S.Emit(TEXT("shatter"),F.By);
			E.X=F.X; E.Z=F.Z; E.Radius=8; E.Element=TEXT("glass");
			if (auto* P=S.Find(F.By)) Pulse(S,*P,F.X,F.Z,8,TEXT("raise_dome"),110,60,TEXT("glass"),360,0,F.Combat.SkillStart);
		}
	}
	S.Warnings.RemoveAll([&S](const FVigilWarning& W){ return W.Move == TEXT("burning_river") && S.Tick >= W.Lands; });
	ScheduleRivers(S);
	const int32 Count = S.Fields.Num();
	for (int32 I=0; I<Count; ++I)
	{
		const auto F = S.Fields[I];
		if (F.Start > S.Tick) continue;
		if (F.Kind == TEXT("fire") || (F.Kind == TEXT("oil") && F.Lit)) FireAt(S,F.X,F.Z,F.R);
		if (F.Kind == TEXT("burning_river"))
		{
			for (int32 K=0; K<S.Fields.Num(); ++K)
			{
				const auto& Pool=S.Fields[K];
				if (Pool.Kind == TEXT("oil") && FMath::Abs(Pool.Z-F.Z)<=F.R+Pool.R) Ignite(S,K);
			}
		}
		if (F.By)
			if (auto* P = S.Find(F.By)) PulseField(S,F,*P);
	}
}
} // namespace VigilCombat
