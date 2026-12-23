#include "VigilMonsters.h"
#include "VigilSkills.h"

namespace VigilMonsters
{
	// First five rosters retain the Three.js wind-ups, active windows, ranges,
	// travel directions, stagger and movement. No difficulty changes timings.
	static const FMove Oarsman[] =
	{
		{TEXT("overhead"), 750, 120, 700, 14, 2, TEXT("arc"), 2.1f, 80},
		{TEXT("lunge"), 600, 260, 800, 17, 4.2f, TEXT("line"), 1.6f, .9f, false, 3.4f}
	};
	static const FMove Archer[] =
	{
		{TEXT("arrow"), 950, 60, 900, 13, 18, TEXT("line"), 18, .5f}
	};
	static const FMove Hound[] =
	{
		{TEXT("leap"), 520, 320, 850, 15, 5.5f, TEXT("line"), 1.3f, .9f, false, 5.8f}
	};
	static const FMove Sentinel[] =
	{
		{TEXT("chain_1"), 700, 130, 250, 20, 2.8f, TEXT("arc"), 2.8f, 130, false, 0, 0, TEXT("chain_2")},
		{TEXT("chain_2"), 480, 130, 300, 20, 3.2f, TEXT("arc"), 2.8f, 130, false, 0, 0, TEXT("chain_3"), true},
		{TEXT("chain_3"), 850, 150, 1200, 32, 3.4f, TEXT("line"), 3.4f, 1.3f, false, 0, 0, NAME_None, true},
		{TEXT("stomp"), 1000, 200, 900, 24, 4, TEXT("ring"), 4.5f, 0, true}
	};
	static const FMove Warden[] =
	{
		{TEXT("sweep_low"), 900, 260, 700, 15, 6.5f, TEXT("arc"), 6.8f, 200, false, 0, 1, TEXT("sweep_high")},
		{TEXT("sweep_high"), 650, 240, 1000, 17, 7, TEXT("arc"), 6.8f, 200, false, 0, -1, NAME_None, true},
		{TEXT("slam"), 1100, 160, 1300, 32, 10, TEXT("line"), 11, 1.8f, true},
		{TEXT("hook"), 950, 220, 900, 20, 13, TEXT("line"), 13, 1},
		{TEXT("anchor"), 1400, 7000, 800, 14, 99, TEXT("ring"), 1.7f, 0, true}
	};

	// The first note commits the floor. His lifted rim is vulnerable for
	// the whole preparation of the reply, with no second turn towards a hero.
	static const FMove Bellfounder[] =
	{
		{TEXT("foundry_toll"), 1500, 100, 100, 15, 14, TEXT("line"), 15, 1.2f, false, 0, 0, TEXT("foundry_echo")},
		{TEXT("foundry_echo"), 1350, 100, 950, 20, 15, TEXT("line"), 15, 1.2f, false, 0, 0, NAME_None, true},
		{TEXT("foundry_sweep"), 1000, 350, 900, 15, 4.35f, TEXT("arc"), 4.4f, 120, false, 0, 1},
		{TEXT("foundry_crush"), 1250, 150, 1200, 26, 8.8f, TEXT("line"), 9, 1.8f, true}
	};

	// The support creatures have a costly interruptible channel and a short
	// fallback attack. The Mourner's gaze check stops both drift and casting.
	static const FMove Moth[] =
	{
		{TEXT("singe"), 830, 160, 720, 9, 3, TEXT("arc"), 3.15f, 90},
		{TEXT("drink"), 1350, 250, 480, 0, 0, NAME_None, 0, 0, false, 0, 0, NAME_None, true}
	};
	static const FMove Mourner[] =
	{
		{TEXT("lament"), 1050, 190, 960, 16, 2.7f, TEXT("ring"), 3.2f, 0, true}
	};
	static const FMove Empress[] =
	{
		{TEXT("column"), 1280, 180, 1150, 24, 19, TEXT("ring"), 2.25f, 0, true},
		{TEXT("vein"), 1160, 190, 930, 19, 16, TEXT("line"), 17, 1.35f, true},
		{TEXT("diadem"), 790, 280, 920, 18, 5, TEXT("arc"), 5.4f, 225, false, 0, 1},
		{TEXT("sunder"), 1550, 340, 920, 22, 0, TEXT("ring"), 5, 0, true, 0, 0, NAME_None, true}
	};
	// The open side of the wake names the stroke. The second stroke has
	// the same wind-up but keeps both oars buried during a longer recovery.
	static const FMove Sounder[] =
	{
		{TEXT("sounder_port"), 1250, 150, 100, 17, 14.2f, TEXT("line"), 14, 8.4f},
		{TEXT("sounder_scull"), 1050, 500, 1200, 18, 2.95f, TEXT("arc"), 2.266738f, 135},
		{TEXT("sounder_starboard"), 1250, 150, 100, 17, 14.2f, TEXT("line"), 14, 8.4f},
		{TEXT("sounder_breaker"), 1400, 150, 1200, 25, 14.2f, TEXT("line"), 14, 3.2f, true}
	};
	static const FMove Horologist[] =
	{
		{TEXT("hour_sweep"), 1200, 467, 1300, 21, 3.65f, TEXT("arc"), 3.65f, 156},
		{TEXT("hour_return"), 1000, 467, 1500, 19, 3.65f, TEXT("arc"), 3.65f, 156},
		{TEXT("hour_sight"), 1300, 100, 1200, 20, 14, TEXT("line"), 13, 1.10f},
		{TEXT("hour_noon"), 2800, 17, 1350, 26, 14, TEXT("ring"), 2.65f, 0, true},
		{TEXT("hour_eclipse"), 800, 400, 800, 0, 0, NAME_None, 0}
	};
	static const FMove Keeper[] =
	{
		{TEXT("keeper_sweep"), 1200, 367, 1200, 20, 3.95f, TEXT("arc"), 3.75f, 144},
		{TEXT("keeper_tamp"), 1300, 133, 1267, 25, 4.40f, TEXT("ring"), 1.40f, 0, true},
		{TEXT("keeper_oil"), 1400, 417, 1400, 17, 18, TEXT("ring"), 1.35f},
		{TEXT("keeper_loss"), 1250, 100, 1300, 21, 3.20f, TEXT("ring"), 3.20f},
		{TEXT("keeper_snuff"), 1800, 17, 1983, 0, 0, NAME_None, 0},
		{TEXT("keeper_draw"), 1000, 17, 983, 0, 0, NAME_None, 0},
		{TEXT("keeper_open"), 1000, 300, 600, 0, 0, NAME_None, 0}
	};
	static const FMove Quadriga[] =
	{
		{TEXT("chariot_charge"), 1360, 980, 1260, 29, 17, TEXT("line"), 2.8f, 3.6f, true, 15.3f},
		{TEXT("bite"), 720, 180, 760, 19, 4.7f, TEXT("arc"), 4.9f, 120},
		{TEXT("furnace"), 1180, 620, 860, 21, 9.5f, TEXT("arc"), 10, 75, true},
		{TEXT("scream"), 970, 250, 800, 14, 6.8f, TEXT("ring"), 7.1f},
		{TEXT("kick"), 800, 200, 850, 23, 5, TEXT("arc"), 5.25f, 125}
	};

	// Borrow the contact geometry from the weapon or skill in the player's
	// hands. The hostile version still has its own warning and damage budget.
	static FMove Held(FName Hero, FName Action, int32 Windup, int32 Active, int32 Recovery,
		float Damage, FName Next = NAME_None, bool bFollowUp = false, FName WeaponSet = NAME_None)
	{
		FVigilBody Source;
		Source.Kind = Hero;
		Source.Build.Hero = Hero;
		Source.Build.WeaponSet = WeaponSet;
		Source.Action = Action;
		const auto* Move = VigilCombat::Detail::MoveFor(Source);
		if (!Move) return {Action, Windup, Active, Recovery, Damage, 0, NAME_None, 0};
		if (!Move->Projectile.IsNone())
		{
			// Use the same maximum reach as the reflected bow and the
			// collision diameter of the actual projectile in the weapon.
			const float Range = FMath::Min(19.f, Move->Range);
			return {Action, Windup, Active, Recovery, Damage, Range, TEXT("line"), Range, 2 * Move->Radius};
		}
		return {Action, Windup, Active, Recovery, Damage, Move->Reach + Move->Step + Move->Dash,
			Move->Shape, Move->Reach, Move->Width, false, Move->Dash, Move->Travel, Next, bFollowUp};
	}

	TConstArrayView<FMove> Reflection(FName Hero, FName WeaponSet)
	{
		static const FMove Spear[] =
		{
			Held(TEXT("martim"), TEXT("thrust_1"), 580, 120, 490, 14, TEXT("sweep_3")),
			Held(TEXT("martim"), TEXT("sweep_3"), 670, 220, 660, 18, NAME_None, true),
			Held(TEXT("martim"), TEXT("shield_rush"), 850, 470, 730, 19),
			{TEXT("harvest"), 1030, 320, 930, 26, 5, TEXT("ring"), 5.2f, 0, true}
		};
		static const FMove Bow[] =
		{
			{TEXT("shot_1"), 750, 120, 620, 14, 19, TEXT("line"), 19, .55f},
			Held(TEXT("toxotes"), TEXT("shove"), 600, 160, 560, 18),
			{TEXT("rain"), 1320, 360, 1060, 26, 19, TEXT("ring"), 3.35f, 0, true}
		};
		static const FMove Staff[] =
		{
			{TEXT("ember_1"), 750, 120, 650, 15, 17, TEXT("line"), 17, .7f},
			Held(TEXT("kandelaptes"), TEXT("staff_sweep"), 680, 240, 650, 17),
			{TEXT("raise_dome"), 1280, 300, 1150, 25, 14, TEXT("ring"), 3.75f, 0, true}
		};
		static const FMove Axe[] =
		{
			Held(TEXT("varangian"), TEXT("axe_1"), 620, 180, 450, 17, TEXT("axe_2")),
			Held(TEXT("varangian"), TEXT("axe_2"), 580, 160, 680, 18, NAME_None, true),
			Held(TEXT("varangian"), TEXT("keel_splitter"), 880, 350, 670, 22),
			{TEXT("shipbreaker"), 1160, 220, 950, 25, 10, TEXT("line"), 10.5f, 1.6f, true}
		};
		static const FMove Sabre[] =
		{
			Held(TEXT("spatharios"), TEXT("sabre_1"), 480, 110, 310, 11, TEXT("sabre_3")),
			Held(TEXT("spatharios"), TEXT("sabre_3"), 520, 140, 490, 15, NAME_None, true),
			Held(TEXT("spatharios"), TEXT("needle_step"), 650, 260, 570, 18),
			{TEXT("silk_cut"), 980, 730, 820, 24, 3, TEXT("ring"), 3.4f, 0, true}
		};
		static const FMove Bell[] =
		{
			Held(TEXT("melodos"), TEXT("mace_3"), 650, 150, 590, 19),
			Held(TEXT("melodos"), TEXT("peal"), 890, 160, 600, 18),
			{TEXT("great_bell"), 1280, 200, 1050, 23, 6, TEXT("ring"), 6.5f, 0, true}
		};
		static const FMove Siphon[] =
		{
			{TEXT("jet_1"), 760, 140, 550, 13, 8, TEXT("line"), 8, .85f},
			Held(TEXT("alchemist"), TEXT("brine"), 790, 170, 500, 10),
			{TEXT("wildfire"), 1150, 920, 960, 24, 9, TEXT("arc"), 9, 40, true}
		};
		// Echoes borrow the equipped light, close attack and first skill.
		// Their ultimates and all original weapon sets keep the old order.
		static const FMove Mattock[] =
		{
			Held(TEXT("martim"), TEXT("mattock_1"), 650, 150, 300, 16, TEXT("mattock_2"), false, TEXT("mattock")),
			Held(TEXT("martim"), TEXT("mattock_2"), 600, 150, 650, 17, NAME_None, true, TEXT("mattock")),
			Held(TEXT("martim"), TEXT("mattock_check"), 550, 100, 550, 12, NAME_None, false, TEXT("mattock")),
			Held(TEXT("martim"), TEXT("shoulder_break"), 950, 270, 850, 21, NAME_None, false, TEXT("mattock")),
			Spear[3]
		};
		static const FMove Crossbow[] =
		{
			Held(TEXT("toxotes"), TEXT("bolt_1"), 850, 30, 700, 17, NAME_None, false, TEXT("crossbow")),
			Held(TEXT("toxotes"), TEXT("stock_strike"), 550, 100, 600, 13, NAME_None, false, TEXT("crossbow")),
			Held(TEXT("toxotes"), TEXT("pinning_roll"), 1050, 30, 800, 18, NAME_None, false, TEXT("crossbow")),
			Bow[2]
		};
		static const FMove Codex[] =
		{
			Held(TEXT("kandelaptes"), TEXT("glyph_1"), 750, 50, 600, 12, NAME_None, false, TEXT("codex")),
			Held(TEXT("kandelaptes"), TEXT("folio_check"), 600, 100, 600, 13, NAME_None, false, TEXT("codex")),
			{TEXT("illuminate"), 1100, 17, 850, 16, 12, TEXT("ring"), 2.4f, 0, true},
			Staff[2]
		};
		if (Hero == TEXT("martim") && WeaponSet == TEXT("mattock")) return Mattock;
		if (Hero == TEXT("toxotes") && WeaponSet == TEXT("crossbow")) return Crossbow;
		if (Hero == TEXT("kandelaptes") && WeaponSet == TEXT("codex")) return Codex;
		if (Hero == TEXT("toxotes")) return Bow;
		if (Hero == TEXT("kandelaptes")) return Staff;
		if (Hero == TEXT("varangian")) return Axe;
		if (Hero == TEXT("spatharios")) return Sabre;
		if (Hero == TEXT("melodos")) return Bell;
		if (Hero == TEXT("alchemist")) return Siphon;
		return Spear;
	}

	const FHost& Find(FName Kind)
	{
		static const FHost Hosts[] =
		{
			{TEXT("drowned_oarsman"), TEXT("Drowned Oarsman"), TEXT("water"), 1, 55, 30, .42f, 1.8f, 2.3f, 10, 190, 1, 46, false, Oarsman},
			{TEXT("cinder_archer"), TEXT("Cinder Archer"), TEXT("ash"), 2, 42, 20, .4f, 1.8f, 2.8f, 19, 245, .72f, 54, false, Archer},
			{TEXT("gilt_hound"), TEXT("Gilt Hound"), TEXT("gold"), 2, 38, 18, .45f, .95f, 5.2f, 18, 295, .8f, 24, false, Hound},
			{TEXT("bronze_sentinel"), TEXT("Bronze Sentinel"), TEXT("bronze"), 7, 260, 110, .65f, 2.5f, 1.7f, 5, 125, 2.5f, 50, false, Sentinel},
			{TEXT("lamp_moth"), TEXT("Lamp Moth"), TEXT("ash"), 3, 48, 22, .45f, 1.95f, 3.6f, 12, 240, .65f, 32, false, Moth},
			{TEXT("marble_mourner"), TEXT("Marble Mourner"), TEXT("marble"), 4, 135, 52, .54f, 2.25f, 3.1f, 11, 210, 2, 72, false, Mourner},
			{TEXT("chain_warden"), TEXT("The Chain-Warden"), TEXT("water"), 1, 2600, 400, 1.25f, 4, 2, 4, 88, 5, 64, true, Warden},
			{TEXT("bellfounder"), TEXT("The Bellfounder"), TEXT("bronze"), 1, 3120, 420, 1.1f, 4.12f, 2.2f, 5, 102, 5, 72, true, Bellfounder},
			{TEXT("porphyry_empress"), TEXT("The Porphyry Empress"), TEXT("marble"), 1, 3100, 360, .94f, 3, 2.65f, 8, 145, 4, 94, true, Empress},
			{TEXT("sounder"), TEXT("The Sounder of the Bosporus"), TEXT("water"), 1, 3360, 435, 1.05f, 3.5f, 2.4f, 6, 135, 5, 90, true, Sounder},
			{TEXT("horologist"), TEXT("The Horologist"), TEXT("bronze"), 1, 3900, 475, 1.06f, 4.42f, 2.35f, 7, 120, 6, 78, true, Horologist},
			{TEXT("keeper"), TEXT("Keeper of Lost Names"), TEXT("bronze"), 1, 4550, 520, 1.05f, 4.f, 2.4f, 7, 135, 6, 78, true, Keeper},
			{TEXT("quadriga"), TEXT("The Quadriga"), TEXT("bronze"), 1, 3800, 520, 1.85f, 4.8f, 3.05f, 8, 115, 8, 56, true, Quadriga},
			{TEXT("echo"), TEXT("The Echo"), TEXT("glass"), 1, 3300, 285, .48f, 1.9f, 4.8f, 22, 285, 1.4f, 37, true, Reflection(TEXT("martim"))}
		};
		for (const FHost& Host : Hosts) if (Kind == Host.Id) return Host;
		return Hosts[0];
	}
}
