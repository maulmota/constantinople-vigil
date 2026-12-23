// Private members of FDirector. The local camera clock is only a marker.
// A held result, a skip and the reduced-motion tableau share one performance.
    bool PlayedDawn = false;

    static bool InApse(const FVigilFrame& F, const FVigilBody* Player)
    {
        return F.DawnSeconds>=0 && F.Watch==(F.Original?9:12) && F.Phase==TEXT("over") && F.Result==TEXT("dawn") &&
               F.Practice==FName{} && Player && Hero(BodyOf(Player->Kind)) && Player->Live();
    }

    void FirstLight()
    {
        // The first game's phrase spans the cut to the summary. Its final
        // D and ten plucks begin at 5.58 s. Leave that whole answer alone.
        Play("sting_dawn", {}, 1, 1, 0, 1, EAccent::Dawn);
        const float Choir=Unit(Packet.Ear.Music/.48f);
        if (Packet.Ear.Effects>0)
            Play("dawn", {}, 1-.66f*Choir, 1, .07f);
        if (Packet.Ear.Ambience<=0) return;
        // The light moves out from the center windows. A wick's breath
        // crests 96 ms after ignition. Keep it on the left of the card.
        auto Light=[this](float At, float Pan, float Gain, float Pitch)
        {
            Packet.Add(Bank->Find("lamp_lit"), {}, Gain, Pitch, At-.096f/Pitch,
                       1, 0, EAccent::Petal, ETimbre::None, 0, Pan);
        };
        Light(1.70f,-.38f,.41f,1);
        Light(3.72f,-.04f,.33f,1.49831f);
    }
