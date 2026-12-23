{
    // Exercise the group at the same positions and viewing distances as the
    // close snuff and the four-player melee after the third return.
    FVigilFrame Study;
    Study.State = TEXT("burning");
    Study.Phase = TEXT("wave");
    Study.LocalId = 1;
    FPacket Before, After;
    FState Left, RightSide;
    for (int32 I = 0; I < 3; ++I)
    {
        auto& Fighter = Study.Bodies.AddDefaulted_GetRef();
        Fighter.Kind = I == 0 ? TEXT("martim") : I == 1 ? TEXT("varangian") : TEXT("keeper");
        Fighter.Hp = Fighter.MaxHp = 140;
        Fighter.Id = I == 0 ? 1 : I == 1 ? 4 : 5;
    }
    auto& A = Study.Bodies[0];
    auto& B = Study.Bodies[1];
    for (int32 Shot = 0; Shot < 2; ++Shot)
    for (int32 Quality = 0; Quality <= 3; ++Quality)
    {
        Study.Quality = Quality;
        A.X = Shot ? 7.10f : 8.90f; A.Z = Shot ? 3.87f : 2.57f;
        B.X = Shot ? 6.09f : 8.39f; B.Z = Shot ? 3.26f : 3.28f;
        Study.Bodies[2].X = Shot ? 4.51f : 10.50f; Study.Bodies[2].Z = Shot ? 3.40f : 2.11f;
        Study.Camera = Shot ? V(232, -1286, 260) : V(569, -380, 260);
        Study.View = (A.World(1.35f) - Study.Camera).Rotation();
        Before.Reset(); After.Reset();
        FShow Reference(Before, Left, Study, nullptr, Vigil::Dt);
        FShow Key(After, RightSide, Study, nullptr, Vigil::Dt);
        Key.PrepareMelee(true);
        if (Key.ShoulderLights.IsEmpty() || Key.ShoulderLights.Num() > 2 ||
            (!Quality && Key.ShoulderLights.Num() > 1) || Key.MeleeAt(B.World()) < .99f)
            return Fail(TEXT("Burning cluster lost its key light or exceeded the light budget"));
        for (const FLux& Edge : Key.ShoulderLights)
        {
            if (!Edge.FighterOnly || Edge.Radius > 150 || Edge.Bright > 1.69f ||
                Edge.P.ContainsNaN() || Edge.P.Z < 117)
                return Fail(TEXT("Shoulder edge spilled onto the environment or exceeded its intensity"));
        }
        const V Ground = Key.Ground(B.World());
        if (Key.FireHeight(Ground, 182, 1) > 59.01f ||
            Key.FireHeight(Ground + 1120 * East, 182, 1) != 182)
            return Fail(TEXT("Ground fire left the knee-height envelope or altered a distant contact"));
        V Sleeve = B.World(1.4f);
        float High = 81, Wide = 47, Alpha = .82f;
        Key.SleeveFire(B.World(), Sleeve, High, Wide, Alpha);
        if (Sleeve.Z > 46.01 || High > 31.01f || Alpha < .60f || Wide < 30)
            return Fail(TEXT("Melee fire crossed the hands or erased the burning condition"));

        // The only adjustment to an explosion is the height of its sheet.
        // Both the friendly chips and the enemy's solid boundary must remain
        // identical between captures with and without the character fill.
        for (int32 Owner : {1, 5})
        {
            Before.Reset(); After.Reset();
            FSign Charge{ESign::Blast, Ground, East, Fire, 181, .57f, Owner, .081f};
            Reference.Sign(Charge);
            Key.Sign(Charge);
            const auto& OldEdge = Before.Batches[Glow].Vertices;
            const auto& NewEdge = After.Batches[Glow].Vertices;
            if (OldEdge.IsEmpty() || OldEdge.Num() != NewEdge.Num() || !Sound(After))
                return Fail(TEXT("Melee shortened a blast footprint"));
            for (int32 J = 0; J < OldEdge.Num(); ++J)
                if (!OldEdge[J].Position.Equals(NewEdge[J].Position, .0001f) ||
                    OldEdge[J].TextureCoordinate[1].X != NewEdge[J].TextureCoordinate[1].X)
                    return Fail(TEXT("Melee changed the attack edge or its brightness"));
        }
        Key.PrepareMelee(false);
        if (!Key.ShoulderLights.IsEmpty() || Key.MeleeAt(Ground) < .99f)
            return Fail(TEXT("Disabling the edge light also disabled the flame clearance"));
    }
    for (FName Nave : {FName(TEXT("drowned")), FName(TEXT("gilded")), FName(TEXT("burning"))})
    {
        Study.State = Nave;
        B.Hp = Nave == TEXT("burning") ? 0 : B.MaxHp;
        FShow Empty(After, Left, Study, nullptr, Vigil::Dt);
        Empty.PrepareMelee(true);
        if (!Empty.Melee.IsEmpty() || !Empty.ShoulderLights.IsEmpty())
            return Fail(TEXT("A solitary hero or a different nave received the Burning fill"));
    }
}
