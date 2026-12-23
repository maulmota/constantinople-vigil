// Private members of FDirector. The local camera clock is only a marker.
// A held result, a skip and the reduced-motion tableau share one performance.
    bool PlayedDawn = false;

    static bool ReserveEnding(const FVigilFrame& F, const FVigilBody* Player)
    {
        // A local vote can arrive many updates before the room decides.
        // Wait for the verdict. A split vote moves the party to the next
        // Watch, where the ordinary RungOut check plays the personal ending.
        if (F.Phase==TEXT("over")) return F.Result!=TEXT("rang_out");
        return F.Phase==TEXT("choice") && F.Watch>=9 &&
               (!Player || VigilDawn::Survivor(F,*Player));
    }

    void FirstLight()
    {
        // The early watches share the last phrase. One small breath
        // catches the first window. Keep both windows and all of XII.
        const bool Small=Packet.Ear.Watch<12;
        Play("sting_dawn", {}, Small ? .76f : 1.f, 1, 0, 1, EAccent::Dawn);
        const float Choir=Unit(Packet.Ear.Music/.48f);
        if (Packet.Ear.Effects>0)
            Play("dawn", {}, (Small ? .82f : 1.f)*(1-.66f*Choir), 1, .07f);
        if (Packet.Ear.Ambience<=0) return;
        // The light moves out from the center windows. A wick's breath
        // crests 96 ms after ignition. Keep it on the left of the card.
        auto Light=[this](float At, float Pan, float Gain, float Pitch)
        {
            Packet.Add(Bank->Find("lamp_lit"), {}, Gain, Pitch, At-.096f/Pitch,
                       1, 0, EAccent::Petal, ETimbre::None, 0, Pan);
        };
        Light(1.70f,-.38f,Small ? .34f : .41f,1);
        if (!Small) Light(3.72f,-.04f,.33f,1.49831f);
    }
