# Vigil native port integration

Module Vigil under Source/Vigil. The public contracts are VigilTypes.h and VigilSim.h. Keep their simulation coordinates in metres. For Unreal use Vigil::World(X,Z,Y) and Vigil::Rotation(Yaw). The global origin is the centre of the floor. X is transverse, Z longitudinal. UE X is +Z and UE Y is -X. A positive simulation yaw is a left turn. Shape angles are full widths in degrees. Tick times are 60 Hz. Menu preview centre is (3050,0,0) in Unreal, facing UE +X.

Identifiers mirror the original shared contracts in PascalCase fields. Think FVigilFrame with Tick plus Phase, Watch, Wave, State directly on it. Use Find(Id) to get a pointer to a hero or enemy in Bodies. No separate players array. No ownership of references beyond the current update. Each frame provides all events since the last render exactly once. Each event uses Type for the event, Move for attack, skill, boon or oath, Kind for projectile/actor type, By for player/source, Target for victim, Id for extra entity or field, Amount for numeric rewards/healing, Damage for damage. Position X,Y,Z. Impulse Dx,Dz. Warnings persist in Frame.Warnings with Shape (ring, line, arc), Move, Red, Lands. All names are FNames. The sound and effects adapters receive the same data. Heroes martim, toxotes, kandelaptes, varangian, spatharios, melodos, alchemist. See Tools/Combat/Actions.md for new skills and movements. Player model display variants come from Body.Build.Look, Body.Build.WeaponSet, Body.Gear and Body.Tier. Use the matching weapon set on the hero and EchoOf on a double. Attack and enemy identifiers match the original or the docs exactly.

Rendering adapters are plain C++ classes, constructed by the local controller. Init(AActor* Owner) receives a dedicated scene AActor with identity transform and USceneComponent root. Implement Shutdown() on teardown. Update(const FVigilFrame& Frame,float DeltaSeconds) called once per rendering frame in order FVigilNave, FVigilActors, FVigilEffects, FVigilAudio. Effects also receives the actors and the rendered water height in centimetres. Actors implements bool Socket(int32 Id,FName Name,FVector& Out) const in UE cm. Frame.Camera and Frame.View are UE centimetres and degrees. AudioMixer and UFS staging enabled. Always include your own dependencies. No unity builds. No engine execution outside the lead's build queue.

The Keeper of Lost Names uses the shared constants in [VigilKeeper.h](Source/Vigil/VigilKeeper.h). The authority owns the lit lamp mask, field identity and expiry, carrier changes and stagger. The walking icon and snuffer use the same centres and contacts as the authority. A capture angle beginning with keeper_ changes only a private practice presentation copy.

## Night and guest state

`FVigilFrame::Original` controls the nine-Watch rule set on the host. Read the same flag from the snapshot for menus, sound, character loading and local feedback. The profile retains its selected item. Use `B.Build.WeaponSet` for the model on the floor, even on a night with temporary equipment. The controller saves once per fighter and night. Use the personal settlement helpers for the Watch and outcome.

`FVigilGuest` buffers the hall and accounts for delayed inputs. Call Receive for each accepted guest view, Command once per sampled input and Release when the input clock is reset. After Sample, Present draws the local hands. Use the scoped authority view for gameplay listeners. The fractional pose clock never changes a combat or audio deadline.

## UI

VigilController.h AVigilController exposes Profile, const FVigilFrame& Frame() const, bool Menu(FName Command, FString Argument=FString()). See ProfileAPI.md for Profile. Each player receives a live 3D character preview on hub screens, with AVigilHUD::PreviewHero() override. Page changes and menu navigation are local to AVigilHUD. It handles bool HandleKey(FKey Key, EInputEvent Event), HandleChar(TCHAR), bool InMenu() const and FName Page. The controller calls HandleKey with menu input and Esc/Start plus all shortcuts the HUD needs. The viewport routes text input. For pause: HUD opens pause and calls Menu("pause"), closes with Menu("resume"). Solo pauses the clock. Online holds the UI locally. Menu commands follow.

|Command|Argument and behavior|
|---|---|
|solo|state and difficulty followed by optional independent boss choices, e.g. gilded lamplight bellfounder sounder horologist keeper. Starts with Profile.Current()|
|host|same as solo, opens a native listen lobby. Frame.Address has LAN address|
|practice|target, state and difficulty, without a night payout|
|join|LAN IP with optional port. Default 7777|
|ready|1 or 0|
|start|host starts the waiting room|
|hub|return to narthex from night, lobby or results|
|quit|close game|
|boon, oath|id string from Local()->Offers or Frame.OathOffers|
|purse|drop id from Local()->Drops. Empty clears|
|ring|bank personally, other players can stay|
|settings|apply profile settings after edits|
|sound|UI cue name|
|all profile commands|same as ProfileAPI.md, automatic preview and settings refresh|

Phases are hub, waiting, breath, wave, boon, choice, over. Local()->Ready and Host for lobby. Until is zero for untimed solo choices. In company play, use the host’s Until for the 20-second blessing and 35-second vote. DecisionAt is a host-only timestamp used to pace automated decisions. The first reward screen after Watch III reserves the second card for the fighter’s signature blessing. NextWave is the next wave tick. Boss true for the boss wave. Outcome in Result. Wave and Watch 1-based. At Watch 9, offer dawn extraction or overtime to face Echo on 12. 12 clears for dawn. All forfeit and ring-out cases credit only the user's own results. Frame.Notice reports transient problems. Hide HUD for -VigilClean captures.
