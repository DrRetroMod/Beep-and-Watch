// Where the buttons are printed on units whose artwork pack has no pressed-button images.
// Left, top, right, bottom as fractions of the named unit picture.
struct Hotspot { const char *game, *image; gw::Action act; float x0, y0, x1, y1; };
using A = gw::Action;
static const Hotspot kHotspots[] = {
    {"gnw_mario", "Unit.png", A::LUp, .073f, .67f, .173f, .78f}, {"gnw_mario", "Unit.png", A::LDown, .073f, .78f, .173f, .89f},
    {"gnw_mario", "Unit.png", A::RUp, .7745f, .67f, .8745f, .78f}, {"gnw_mario", "Unit.png", A::RDown, .7745f, .78f, .8745f, .89f},
    {"gnw_mario", "Unit.png", A::GameA, .588f, .66f, .624f, .74f}, {"gnw_mario", "Unit.png", A::GameB, .637f, .66f, .673f, .74f},
    {"gnw_mario", "Unit.png", A::Time, .684f, .66f, .72f, .74f}, {"gnw_mario", "Unit.png", A::Acl, .318f, .68f, .342f, .72f},
    {"gnw_mario", "Unit.png", A::Alarm, .363f, .68f, .387f, .72f},

    {"gnw_mariocmt", "Unit-Only.png", A::Left, .10f, .71f, .249f, .83f}, {"gnw_mariocmt", "Unit-Only.png", A::Right, .249f, .71f, .41f, .83f},
    {"gnw_mariocmt", "Unit-Only.png", A::Button1, .68f, .77f, .80f, .835f}, {"gnw_mariocmt", "Unit-Only.png", A::GameA, .52f, .727f, .58f, .75f},
    {"gnw_mariocmt", "Unit-Only.png", A::GameB, .614f, .727f, .674f, .75f}, {"gnw_mariocmt", "Unit-Only.png", A::Time, .708f, .727f, .768f, .75f},
    {"gnw_mariocmt", "Unit-Only.png", A::Acl, .482f, .78f, .514f, .797f}, {"gnw_mariocmt", "Unit-Only.png", A::Alarm, .482f, .815f, .514f, .832f},

    {"gnw_pinball", "PB-59.png", A::Left, .088f, .81f, .176f, .881f}, {"gnw_pinball", "PB-59.png", A::Right, .825f, .81f, .913f, .881f},
    {"gnw_pinball", "PB-59.png", A::GameA, .83f, .561f, .888f, .592f}, {"gnw_pinball", "PB-59.png", A::GameB, .83f, .614f, .888f, .645f},
    {"gnw_pinball", "PB-59.png", A::Time, .83f, .666f, .888f, .698f}, {"gnw_pinball", "PB-59.png", A::Alarm, .91f, .595f, .933f, .615f},
    {"gnw_pinball", "PB-59.png", A::Acl, .91f, .648f, .933f, .668f},

    {"gnw_popeyep", "Unit.png", A::Left, .157f, .687f, .252f, .74f}, {"gnw_popeyep", "Unit.png", A::Right, .252f, .687f, .347f, .74f},
    {"gnw_popeyep", "Unit.png", A::Button1, .68f, .665f, .805f, .76f}, {"gnw_popeyep", "Unit.png", A::GameA, .54f, .852f, .60f, .876f},
    {"gnw_popeyep", "Unit.png", A::GameB, .637f, .852f, .697f, .876f}, {"gnw_popeyep", "Unit.png", A::Time, .733f, .852f, .793f, .876f},
    {"gnw_popeyep", "Unit.png", A::Acl, .604f, .93f, .63f, .946f}, {"gnw_popeyep", "Unit.png", A::Alarm, .70f, .93f, .726f, .946f},

    {"gnw_snoopyp", "Unit.png", A::Left, .157f, .687f, .252f, .74f}, {"gnw_snoopyp", "Unit.png", A::Right, .252f, .687f, .347f, .74f},
    {"gnw_snoopyp", "Unit.png", A::Button1, .68f, .665f, .805f, .76f}, {"gnw_snoopyp", "Unit.png", A::GameA, .54f, .852f, .60f, .876f},
    {"gnw_snoopyp", "Unit.png", A::GameB, .637f, .852f, .697f, .876f}, {"gnw_snoopyp", "Unit.png", A::Time, .733f, .852f, .793f, .876f},
    {"gnw_snoopyp", "Unit.png", A::Acl, .604f, .93f, .63f, .946f}, {"gnw_snoopyp", "Unit.png", A::Alarm, .70f, .93f, .726f, .946f},

    {"gnw_zelda", "ZL-65.png", A::Up, .105f, .788f, .161f, .828f}, {"gnw_zelda", "ZL-65.png", A::Down, .105f, .866f, .161f, .906f},
    {"gnw_zelda", "ZL-65.png", A::Left, .058f, .824f, .108f, .87f}, {"gnw_zelda", "ZL-65.png", A::Right, .158f, .824f, .206f, .87f},
    {"gnw_zelda", "ZL-65.png", A::Button1, .828f, .816f, .908f, .878f}, {"gnw_zelda", "ZL-65.png", A::GameA, .83f, .562f, .888f, .592f},
    {"gnw_zelda", "ZL-65.png", A::GameB, .83f, .614f, .888f, .645f}, {"gnw_zelda", "ZL-65.png", A::Time, .83f, .667f, .888f, .698f},
    {"gnw_zelda", "ZL-65.png", A::Alarm, .911f, .595f, .934f, .615f}, {"gnw_zelda", "ZL-65.png", A::Acl, .911f, .648f, .934f, .668f},
#define SUPER_COLOR(game, image) \
    {game, image, A::Left, .12f, .785f, .243f, .838f}, {game, image, A::Right, .243f, .785f, .366f, .838f}, \
    {game, image, A::GameA, .418f, .922f, .496f, .95f}, {game, image, A::GameB, .55f, .922f, .628f, .95f}, {game, image, A::Time, .68f, .922f, .757f, .95f}, \
    {game, image, A::Acl, .328f, .926f, .362f, .944f}, {game, image, A::Alarm, .824f, .926f, .858f, .944f}
    SUPER_COLOR("gnw_ssparky", "Unit.png"), {"gnw_ssparky", "Unit.png", A::Button1, .715f, .772f, .872f, .852f},
    SUPER_COLOR("gnw_cgrab", "Unit.png"), {"gnw_cgrab", "Unit.png", A::Up, .755f, .758f, .84f, .814f}, {"gnw_cgrab", "Unit.png", A::Down, .755f, .814f, .84f, .87f},
    SUPER_COLOR("gnw_cgrab", "UnitW.png"), {"gnw_cgrab", "UnitW.png", A::Up, .755f, .758f, .84f, .814f}, {"gnw_cgrab", "UnitW.png", A::Down, .755f, .814f, .84f, .87f},
#undef SUPER_COLOR
    // Packs with images for some buttons only; these fill in the rest. The named image spans the whole unit.
#define TINY(game) {game, "Animation/Grey-Flat-1.png", A::Alarm, .911f, .595f, .934f, .615f}, {game, "Animation/Grey-Flat-1.png", A::Acl, .911f, .648f, .934f, .668f}
#define CROSS(game) \
    {game, "Animation/Grey-Flat-1.png", A::Up, .105f, .788f, .161f, .828f}, {game, "Animation/Grey-Flat-1.png", A::Down, .105f, .866f, .161f, .906f}, \
    {game, "Animation/Grey-Flat-1.png", A::Left, .058f, .824f, .108f, .87f}, {game, "Animation/Grey-Flat-1.png", A::Right, .158f, .824f, .206f, .87f}, TINY(game)
#define ROCKERS(game) \
    {game, "Animation/Grey-Flat-1.png", A::Up, .10f, .785f, .165f, .847f}, {game, "Animation/Grey-Flat-1.png", A::Down, .10f, .847f, .165f, .909f}, \
    {game, "Animation/Grey-Flat-1.png", A::Left, .79f, .82f, .867f, .873f}, {game, "Animation/Grey-Flat-1.png", A::Right, .867f, .82f, .945f, .873f}, TINY(game)
    CROSS("gnw_dkong"), CROSS("gnw_dkong2"), CROSS("gnw_ghouse"), CROSS("gnw_bsweep"), CROSS("gnw_gcliff"),
    ROCKERS("gnw_mickdon"), ROCKERS("gnw_squish"),
    TINY("gnw_opanic"), TINY("gnw_bjack"), TINY("gnw_sbuster"),
#define SIDE_BY_SIDE(game, image) \
    {game, image, A::GameA, .588f, .66f, .624f, .74f}, {game, image, A::GameB, .637f, .66f, .673f, .74f}, {game, image, A::Time, .684f, .66f, .72f, .74f}, \
    {game, image, A::Acl, .318f, .68f, .342f, .72f}, {game, image, A::Alarm, .363f, .68f, .387f, .72f}
    SIDE_BY_SIDE("gnw_rshower", "Unit.png"), SIDE_BY_SIDE("gnw_lboat", "Animation/Left-Flat.png"),
    {"gnw_rshower", "Unit.png", A::Up, .11f, .68f, .15f, .75f}, {"gnw_rshower", "Unit.png", A::Down, .11f, .82f, .15f, .89f},
    {"gnw_rshower", "Unit.png", A::Left, .07f, .745f, .11f, .82f}, {"gnw_rshower", "Unit.png", A::Right, .15f, .745f, .19f, .82f},
#define PANORAMA(game) {game, "Animation/Grey-Flat-1.png", A::Acl, .604f, .93f, .63f, .946f}, {game, "Animation/Grey-Flat-1.png", A::Alarm, .70f, .93f, .726f, .946f}
    PANORAMA("gnw_dkjrp"), PANORAMA("gnw_mbaway"), PANORAMA("gnw_mmousep"), PANORAMA("gnw_dkcirc"),
    {"gnw_mbaway", "Animation/Grey-Flat-1.png", A::Left, .157f, .687f, .252f, .74f}, {"gnw_mbaway", "Animation/Grey-Flat-1.png", A::Right, .252f, .687f, .347f, .74f},
    {"gnw_dkjrp", "Animation/Grey-Flat-1.png", A::Up, .215f, .66f, .285f, .695f}, {"gnw_dkjrp", "Animation/Grey-Flat-1.png", A::Down, .215f, .735f, .285f, .77f},
    {"gnw_dkjrp", "Animation/Grey-Flat-1.png", A::Left, .16f, .69f, .22f, .74f}, {"gnw_dkjrp", "Animation/Grey-Flat-1.png", A::Right, .28f, .69f, .34f, .74f},
    // ACL and Alarm: small holes on the original units, never part of a pack's button images
#define SPOT(game, image, act, x, y, rx, ry) {game, image, act, x - rx, y - ry, x + rx, y + ry}
    SPOT("gnw_ball", "Animation/Grey-Flat-1.png", A::Acl, .334f, .868f, .018f, .027f),
    SPOT("gnw_flagman", "Animation/Grey-Flat-1.png", A::Acl, .334f, .868f, .018f, .027f),
    SPOT("gnw_vermin", "Animation/Grey-Flat-1.png", A::Acl, .334f, .868f, .018f, .027f),
    SPOT("gnw_fires", "Animation/Grey-Flat-1.png", A::Acl, .334f, .868f, .018f, .027f),
    SPOT("gnw_judge", "Animation/Grey-Flat-1.png", A::Acl, .334f, .868f, .018f, .027f),
    SPOT("gnw_manholeg", "Animation/Grey-Flat-1.png", A::Acl, .290f, .867f, .018f, .027f), SPOT("gnw_manholeg", "Animation/Grey-Flat-1.png", A::Alarm, .374f, .867f, .018f, .027f),
    SPOT("gnw_helmet", "Animation/Grey-Flat-1.png", A::Acl, .290f, .867f, .018f, .027f), SPOT("gnw_helmet", "Animation/Grey-Flat-1.png", A::Alarm, .374f, .867f, .018f, .027f),
    SPOT("gnw_lion", "Animation/Grey-Flat-1.png", A::Acl, .290f, .867f, .018f, .027f), SPOT("gnw_lion", "Animation/Grey-Flat-1.png", A::Alarm, .374f, .867f, .018f, .027f),
    SPOT("gnw_pchute", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_pchute", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_octopus", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_octopus", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_popeye", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_popeye", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_chef", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_chef", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_mmouse", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_mmouse", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_egg", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_egg", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_fire", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_fire", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_tbridge", "Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_tbridge", "Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_fireatk", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_fireatk", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_stennis", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_stennis", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_dkjr", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_dkjr", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_mariocm", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_mariocm", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_manhole", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_manhole", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_tfish", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_tfish", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_mariotj", "Animation/Grey-Flat-1.png", A::Alarm, .938f, .193f, .018f, .03f), SPOT("gnw_mariotj", "Animation/Grey-Flat-1.png", A::Acl, .938f, .307f, .018f, .03f),
    SPOT("gnw_climbern", "Animation/Grey-Flat-1.png", A::Acl, .936f, .193f, .018f, .03f),
    SPOT("gnw_smbn", "Animation/Grey-Flat-1.png", A::Acl, .936f, .193f, .018f, .03f),
    SPOT("gnw_bfightn", "Animation/Grey-Flat-1.png", A::Acl, .936f, .193f, .018f, .03f),
    SPOT("gnw_smb", "Unit.png", A::Acl, .110f, .213f, .024f, .055f), SPOT("gnw_smb", "Unit.png", A::Alarm, .167f, .213f, .024f, .055f),
    SPOT("gnw_climber", "Unit.png", A::Acl, .110f, .213f, .024f, .055f), SPOT("gnw_climber", "Unit.png", A::Alarm, .167f, .213f, .024f, .055f),
    SPOT("gnw_bfight", "Unit.png", A::Acl, .110f, .213f, .024f, .055f), SPOT("gnw_bfight", "Unit.png", A::Alarm, .167f, .213f, .024f, .055f),
    SPOT("gnw_boxing", "Unit.png", A::Alarm, .887f, .564f, .0128f, .0234f), SPOT("gnw_boxing", "Unit.png", A::Acl, .887f, .652f, .0128f, .0234f),
    SPOT("gnw_dkong3", "Unit.png", A::Alarm, .887f, .564f, .0128f, .0234f), SPOT("gnw_dkong3", "Unit.png", A::Acl, .887f, .652f, .0128f, .0234f),
    SPOT("gnw_dkhockey", "Unit.png", A::Alarm, .887f, .564f, .0128f, .0234f), SPOT("gnw_dkhockey", "Unit.png", A::Acl, .887f, .652f, .0128f, .0234f),
#undef SPOT
#undef TINY
#undef CROSS
#undef ROCKERS
#undef SIDE_BY_SIDE
#undef PANORAMA
};

// What changes its shade while one of these buttons is held, where that is not the area to touch: one arm of a cross or half of a rocker.
// light: the button is black, so it gets lighter instead of darker.
struct PressedSpot { const char* games; gw::Action act; float x0, y0, x1, y1; bool light = false, line = false, round = false; }; // line: an arrow drawn in lines, which lights up; round: exactly this box, with round ends
static const PressedSpot kPressed[] = {
#define ARMS(games, l, t, r, b, l2, t2, r2, b2, light) /* the whole cross, and the square in its middle */ \
    {games, A::Up, l2, t, r2, t2, light}, {games, A::Down, l2, b2, r2, b, light}, {games, A::Left, l, t2, l2, b2, light}, {games, A::Right, r2, t2, r, b2, light}
#define UPRIGHT(games, up, down, l, t, r, b) {games, up, l, t, r, (t + b) / 2}, {games, down, l, (t + b) / 2, r, b}
#define LYING(games, l, t, r, b, light) {games, A::Left, l, t, (l + r) / 2, b, light}, {games, A::Right, (l + r) / 2, t, r, b, light}
    ARMS("dkong dkong2", .061f, .790f, .197f, .904f, .101f, .826f, .154f, .870f, true),
    ARMS("ghouse bsweep gcliff zelda", .063f, .791f, .196f, .905f, .102f, .827f, .155f, .871f, false),
    ARMS("rshower", .074f, .704f, .163f, .863f, .103f, .757f, .136f, .811f, false),
    ARMS("dkjrp", .168f, .655f, .335f, .779f, .222f, .697f, .280f, .738f, false),
    UPRIGHT("mickdon squish", A::Up, A::Down, .104f, .789f, .157f, .900f), LYING("mickdon squish", .795f, .824f, .934f, .869f, false),
    UPRIGHT("mario", A::LUp, A::LDown, .1045f, .702f, .142f, .858f), UPRIGHT("mario", A::RUp, A::RDown, .806f, .702f, .843f, .858f),
    LYING("popeyep snoopyp mbaway", .167f, .696f, .336f, .734f, false),
    LYING("cgrab", .129f, .789f, .363f, .831f, false), UPRIGHT("cgrab", A::Up, A::Down, .753f, .759f, .846f, .868f), LYING("ssparky", .129f, .789f, .360f, .831f, true),
    {"mariocmt", A::Left, .110f, .797f, .177f, .821f, true, true}, {"mariocmt", A::Right, .334f, .797f, .402f, .821f, true, true},
    {"ssparky", A::Button1, .722f, .776f, .865f, .846f, true}, {"zelda", A::Button1, .828f, .816f, .908f, .878f, true},
    {"pinball", A::Left, .088f, .81f, .176f, .881f, true, false, true}, {"pinball", A::Right, .825f, .81f, .913f, .881f, true, false, true},
    {"zelda", A::GameA, .83f, .562f, .888f, .592f, true}, {"zelda", A::GameB, .83f, .614f, .888f, .645f, true}, {"zelda", A::Time, .83f, .667f, .888f, .698f, true},
    {"cgrab ssparky", A::GameA, .4177f, .9255f, .4933f, .9475f, false, false, true}, {"cgrab ssparky", A::GameB, .550f, .9255f, .626f, .9475f, false, false, true}, {"cgrab ssparky", A::Time, .682f, .9255f, .759f, .9475f, false, false, true},
    {"mario rshower lboat", A::GameA, .594f, .672f, .618f, .734f, true}, {"mario rshower lboat", A::GameB, .643f, .672f, .667f, .734f, true}, {"mario rshower lboat", A::Time, .690f, .672f, .714f, .734f, true},
#undef ARMS
#undef UPRIGHT
#undef LYING
};
