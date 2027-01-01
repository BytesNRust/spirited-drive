/* test_pursuit.c: called patrols, roadblocks, spikes and turning. Part of that file: included there, after its helpers, so one run counts every check. */

static Car third, fourth;

/* a third and a fourth patrol, in slots 4 and 5 */
static void more_patrols(void)
{
    memset(&third, 0, sizeof third);
    memset(&fourth, 0, sizeof fourth);
    race.cars[4] = &third, race.cars[5] = &fourth;
    third.index = 4, fourth.index = 5;
    third.flags_51a = fourth.flags_51a = 4;
}

/* a patrol chasing a racer at speed calls the free one ahead after ten seconds, then one every twenty */
static void test_reinforcements(void)
{
    reset();
    more_patrols();
    race.car_count = 6;
    human.speed = human.ai_speed = MPS(50);
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(race.pursuit.target[2], 1);
    second.node = 60, third.node = 400, fourth.node = 700;   /* 50 behind the racer, 290 and 590 ahead */
    third.flags_176[0] = 2;                                /* waiting at the road's side */
    steps(299);
    CHECK_EQ_INT(race.pursuit.sent[3] + race.pursuit.sent[4] + race.pursuit.sent[5], 0);
    steps(1);
    CHECK_EQ_INT(race.pursuit.sent[4], 1);                 /* the nearest of those ahead, not the nearest */
    CHECK_EQ_INT(race.pursuit.sent[3] + race.pursuit.sent[5], 0);
    CHECK_EQ_INT(third.flags_176[0] & 2, 0);               /* it sets off */
    CHECK_EQ_INT(race.pursuit.target[4], 0);
    steps(599);
    CHECK_EQ_INT(race.pursuit.sent[5], 0);
    steps(1);
    CHECK_EQ_INT(race.pursuit.sent[5], 1);
    steps(600);
    CHECK_EQ_INT(race.pursuit.sent[3], 1);                 /* none is left ahead */
    steps(700);                                            /* and nobody at all */
    CHECK_EQ_INT(race.pursuit.target[2], 1);
}

/* the clock stands still while the racer is not speeding, and starts again when nobody chases it */
static void test_no_reinforcements(void)
{
    reset();
    human.speed = human.ai_speed = MPS(50);
    pursuit_tick(&race, &cop, 2);
    second.node = 400;
    steps(200);
    human.ai_speed = MPS(31);
    steps(1000);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
    human.ai_speed = MPS(50);
    race.pursuit.target[2] = 0;
    steps(1);
    race.pursuit.target[2] = 1;
    steps(299);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
    steps(1);
    CHECK_EQ_INT(race.pursuit.sent[3], 1);
    race.pursuit.sent[3] = 0;
    second.flags_51a = 0;                                  /* a patrol that is out of the race is not called */
    steps(700);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
}

/* the called patrol waits, goes slowly to meet the racer from ahead, is up to speed when it comes, and joins the chase */
static void test_sent_joins(void)
{
    reset();
    human.speed = human.ai_speed = MPS(31);                /* not speeding by enough to be noticed */
    race.pursuit.target[2] = 1, cop.flags_175 = 4;
    race.pursuit.sent[3] = 1;
    second.node = 300;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.sent[3], 1);                 /* 190 nodes off: no escape */
    CHECK_EQ_INT(race.pursuit.target[3], 0);
    CHECK_EQ_INT(race.pursuit.escapes[0], 0);
    human.speed = human.ai_speed = MPS(50);
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), 0);     /* no lanes to come by: it waits for the racer */
    second.node = 230;
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(12));
    second.node = 165;
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(40));
    second.node = 40;                                      /* behind: as fast as a chase far off */
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(60));
    second.node = 300, second.flags_175 = 0x10;            /* coming the other way: at its patrol speed */
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3) < -MPS(30), 1);
    second.flags_175 = 0, second.node = 135;
    human.ai_speed = MPS(31);
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.target[3], 1);               /* called, it needs no speeding to see */
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
    CHECK_EQ_INT(second.flags_175 & 4, 4);
}

/* with nobody after the racer, or the racer stopped, the called patrol goes back on patrol */
static void test_sent_called_off(void)
{
    reset();
    human.speed = human.ai_speed = MPS(31);
    race.pursuit.sent[3] = 1, second.node = 300;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
    race.pursuit.target[2] = race.pursuit.sent[3] = 1;
    race.pursuit.stopped[0] = 500;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(race.pursuit.sent[3], 0);
}

/* the lanes of the node: left of the centre, right of it */
static void lanes(int32_t node, uint8_t left_right)
{
    track_data[0x98c + 36 * node + 4] = left_right;
}

/* called from far ahead, out of every player's sight, the patrol drives towards the racer, and turns the race's way before it comes in sight */
static void test_sent_from_far(void)
{
    road();
    tri.node_count = 1024;
    race.tick = PURSUIT_QUIET_TICKS;
    human.speed = human.ai_speed = MPS(50), human.node = 10;
    race.pursuit.target[2] = 1, cop.flags_175 = 4, cop.node = 5;
    race.pursuit.sent[3] = 1;
    lanes(0, 0x22), lanes(200, 0x22), lanes(120, 0x22), lanes(140, 0x22);
    second.node = 200, second.ai_speed = MPS(30);          /* 190 ahead */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0x10);
    CHECK_EQ_INT(second.ai_speed, 0);                      /* never driven backwards */
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3) < -MPS(30), 1);
    second.ai_speed = -MPS(33);
    second.node = 140;                                     /* still on its way */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0x10);
    CHECK_EQ_INT(second.ai_speed, -MPS(33));
    second.node = 120;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0);
    CHECK_EQ_INT(second.ai_speed, 0);
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), MPS(12));
    second.node = 140;                                     /* and does not change its mind */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0);
    CHECK_EQ_INT(race.pursuit.sent[3], 1);

    second.node = 200, lanes(200, 0x02);                   /* a road one way only */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0);
    lanes(200, 0x22);
    race.humans = 2, rival.node = 180;                     /* the other player would see it */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0);
    race.humans = 1;                                       /* a computer car does not */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(second.flags_175 & 0x10, 0x10);
}

/* a racer on a two lane road, one patrol after it, one called 160 nodes ahead and another free further on */
static void roadblock_scene(uint32_t seed)
{
    road();
    more_patrols();
    tri.node_count = 1024, race.car_count = 6;
    for (int32_t i = 0; i < 256; i++) lanes(i, 0x11);
    race_random_seed(&race, seed);
    for (int i = 0; i < 16; i++) race_random(&race);       /* as well into a race: the first ones of small seeds are alike */
    third.flags_174 = fourth.flags_174 = 8;
    second.physics = third.physics = fourth.physics = 3;
    human.speed = human.ai_speed = MPS(50), human.node = 10, rival.node = 10;
    race.pursuit.target[2] = 1, cop.flags_175 = 4, cop.node = 5;
    race.pursuit.sent[3] = 1;
    second.node = 170, third.node = 220, fourth.node = 700;
    second.ai_speed = MPS(12), third.ai_speed = -MPS(30), third.flags_175 = 0x10;
}

static int crossed(int32_t slot)
{
    const int32_t angle = pursuit_swing(&race, race.cars[slot]);
    return angle > 0x800000 / 180 * 61 && angle < 0x800000 / 180 * 96;
}

/* the first seed whose draw sets a roadblock up */
static uint32_t blocking_seed(void)
{
    for (uint32_t seed = 1; seed < 100; seed++) {
        roadblock_scene(seed);
        pursuit_tick(&race, &second, 3);
        if (crossed(3)) return seed;
    }
    return 0;
}

/* half of the patrols called ahead stand across the road with another, four nodes on, before the racer comes in sight */
static void test_roadblock(void)
{
    const uint32_t seed = blocking_seed();
    CHECK_EQ_INT(seed != 0, 1);
    CHECK_EQ_INT(crossed(4), 1);                           /* the free one is fetched */
    CHECK_EQ_INT(race.pursuit.sent[4], 1);
    CHECK_EQ_INT(crossed(5), 0);
    CHECK_EQ_INT(third.node - second.node, 4);
    CHECK_EQ_INT(second.ai_target_lateral > 0 && third.ai_target_lateral < 0, 1);   /* a half of the road each */
    CHECK_EQ_INT(second.flags_51a & third.flags_51a & 4, 4);
    CHECK_EQ_INT((second.flags_175 | third.flags_175) & 0x10, 0);
    CHECK_EQ_INT(second.ai_speed | third.ai_speed, 0);
    human.node = 155;                                      /* in sight: they stay */
    steps(100);
    pursuit_tick(&race, &second, 3);
    pursuit_tick(&race, &third, 4);
    CHECK_EQ_INT(crossed(3) && crossed(4), 1);
    CHECK_EQ_INT(race.pursuit.target[3] | race.pursuit.target[4], 0);
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3), 0);
    human.node = 180;                                      /* past: both turn along the road and chase */
    pursuit_tick(&race, &second, 3);
    pursuit_tick(&race, &third, 4);
    CHECK_EQ_INT(race.pursuit.target[3], 1);
    CHECK_EQ_INT(race.pursuit.target[4], 1);
    steps(30);
    CHECK_EQ_INT(pursuit_swing(&race, &second) | pursuit_swing(&race, &third), 0);
    CHECK_EQ_INT(pursuit_speed(&race, &second, 3) > MPS(40), 1);
}

/* the draw is once for each call, and one in two */
static void test_roadblock_draw(void)
{
    int set = 0;
    for (uint32_t seed = 1; seed <= 400; seed++) {
        roadblock_scene(seed);
        for (int i = 0; i < 10; i++) pursuit_tick(&race, &second, 3);
        set += crossed(3);
    }
    CHECK_EQ_INT(set > 150, 1);
    CHECK_EQ_INT(set < 250, 1);
}

/* not on a wide road, not where a player sees it done, not half a minute and more ahead, not with nobody to help */
static void test_no_roadblock(void)
{
    const uint32_t seed = blocking_seed();
    roadblock_scene(seed);
    for (int32_t i = 0; i < 256; i++) lanes(i, 0x22);
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 0);
    for (int32_t i = 0; i < 256; i++) lanes(i, 0x11);      /* where the road narrows it is still to draw */
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 1);
    roadblock_scene(seed);
    human.node = 100;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 0);
    roadblock_scene(seed);
    human.speed = human.ai_speed = MPS(31);
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 0);
    roadblock_scene(seed);
    race.humans = 2, rival.node = 225;                     /* the other player is by the one to fetch */
    third.flags_51a = 0, fourth.node = 230;
    pursuit_tick(&race, &second, 3);
    CHECK_EQ_INT(crossed(3), 0);
}

/* with the chase over, or one of them hit, it goes back on patrol */
static void test_roadblock_ends(void)
{
    blocking_seed();
    race.pursuit.target[2] = 0;
    pursuit_tick(&race, &second, 3);
    pursuit_tick(&race, &third, 4);
    CHECK_EQ_INT(race.pursuit.sent[3] | race.pursuit.sent[4], 0);
    steps(30);
    CHECK_EQ_INT(pursuit_swing(&race, &second) | pursuit_swing(&race, &third), 0);
    blocking_seed();
    second.physics = 4;
    steps(30);
    CHECK_EQ_INT(pursuit_swing(&race, &second), 0);
    CHECK_EQ_INT(crossed(4), 1);
}

/* three cones and three flares lie before the roadblock, on the side of its first car; they outlast it by five to thirty five seconds */
static void test_roadblock_pieces(void)
{
    blocking_seed();
    const Roadblock *const site = &race.pursuit.sites[0];
    CHECK_EQ_INT(site->node, second.node);
    CHECK_EQ_INT(site->standing, 7);
    CHECK_EQ_INT(site->burn >= 150 && site->burn <= 1050, 1);
    const int burn = site->burn;
    int32_t cone[3], flare[3];
    CHECK_EQ_INT(roadblock_piece(&race, site, ROADBLOCK_CONE, 1, cone), 1);
    CHECK_EQ_INT(roadblock_piece(&race, site, ROADBLOCK_FLARE, 1, flare), 1);
    CHECK_EQ_INT(flare[2] < cone[2] && cone[2] < second.z, 1);   /* the road runs along z */
    steps(200);
    CHECK_EQ_INT(site->burn, burn);                        /* lit as long as it stands */
    race.pursuit.sent[3] = race.pursuit.sent[4] = 0;
    steps(burn - 1);
    CHECK_EQ_INT(site->burn, 1);
    steps(1);
    CHECK_EQ_INT(site->burn, 0);
    CHECK_EQ_INT(roadblock_piece(&race, site, ROADBLOCK_CONE, 1, cone), 0);
}

/* the same call with no roadblock: ten seconds before the racer comes one patrol in three leaves a spike strip in its lane */
static void spikes_scene(uint32_t seed)
{
    roadblock_scene(seed);
    race.pursuit.block[3] = 1;                             /* drawn: none */
    human.node = 100;                                      /* 70 nodes at 50 m/s: 8.4 s */
    second.flags_175 = 0;
    second.road_lateral = MPS(2);
}

static void test_spikes_draw(void)
{
    int laid = 0;
    for (uint32_t seed = 1; seed <= 600; seed++) {
        spikes_scene(seed);
        for (int i = 0; i < 10; i++) pursuit_tick(&race, &second, 3);
        laid += race.pursuit.strips[3].laid;
        if (!race.pursuit.strips[3].laid) continue;
        CHECK_EQ_INT(race.pursuit.strips[3].node, 170);
        CHECK_EQ_INT(race.pursuit.strips[3].lateral, MPS(2));
    }
    CHECK_EQ_INT(laid > 160, 1);
    CHECK_EQ_INT(laid < 240, 1);
}

/* not further off than ten seconds, not by a patrol standing in a roadblock, not by one that comes towards the racer */
static void test_no_spikes(void)
{
    int laid = 0;
    for (uint32_t seed = 1; seed <= 60; seed++) {
        spikes_scene(seed);
        human.node = 80;                                   /* 10.8 s */
        pursuit_tick(&race, &second, 3);
        laid += race.pursuit.strips[3].laid;
        spikes_scene(seed);
        race.pursuit.block[3] = 2;
        pursuit_tick(&race, &second, 3);
        laid += race.pursuit.strips[3].laid;
        spikes_scene(seed);
        race.humans = 2, rival.node = 150, second.flags_175 = 0x10;   /* another player by it: it does not face round */
        pursuit_tick(&race, &second, 3);
        laid += race.pursuit.strips[3].laid;
    }
    CHECK_EQ_INT(laid, 0);
}

/* the steps run the strips: a racer that drives over one has flat tyres */
static void test_spikes_run(void)
{
    spikes_scene(1);
    spikes_lay(&race, 3, MPS(3));
    steps(SPIKES_ARMING);
    rival.flags_51a = 4, rival.speed = MPS(30), rival.node = 170, rival.road_lateral = MPS(2), rival.body_extent_a = 0xe000;
    steps(1);
    CHECK_EQ_INT(spikes_flat(&race, 1), SPIKES_LEFT | SPIKES_RIGHT);
}

/* a car driving over a cone knocks it down; the ones beside it stand */
static void test_roadblock_cones(void)
{
    blocking_seed();
    const Roadblock *const site = &race.pursuit.sites[0];
    human.flags_51a = 4;
    human.node = site->node - ROADBLOCK_CONE_NODES, human.speed = MPS(20);
    human.body_extent_a = 0x8000;
    human.road_lateral = roadblock_lateral(site, 0);
    steps(1);
    CHECK_EQ_INT(site->standing, 6);
    human.road_lateral = -MPS(3);                          /* the open half of the road */
    steps(1);
    CHECK_EQ_INT(site->standing, 6);
}

/* behind the racer the nearest patrol leads beside it, the second takes the other side, the rest hold places further back */
static void test_group(void)
{
    reset();
    more_patrols();
    human.speed = human.ai_speed = MPS(40), human.node = 110;
    cop.node = 107, second.node = 109, third.node = 107, fourth.node = 106;
    for (int i = 2; i < 6; i++) race.pursuit.target[i] = 1;
    second.road_lateral = -MPS(3);                         /* the leader is on the racer's left */
    CHECK_EQ_INT(pull(3, 4), 1);                           /* the second in line goes for its right */
    CHECK_EQ_INT(pull(5, 4), 0);
    CHECK_EQ_INT(pull(5, 5), -1);                          /* no lane there: the one beside, as alone */
    second.road_lateral = MPS(3);
    CHECK_EQ_INT(pull(5, 4), -1);
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2) > MPS(42), 1);     /* three behind: it closes up */
    CHECK_EQ_INT(pursuit_speed(&race, &third, 4), MPS(40));       /* the third's place is three behind: level with it */
    CHECK_EQ_INT(pursuit_speed(&race, &fourth, 5), MPS(38));      /* the fourth's six: too near */
    fourth.node = 100;
    CHECK_EQ_INT(pursuit_speed(&race, &fourth, 5) > MPS(40), 1);
    human.speed = human.ai_speed = MPS(1), fourth.node = 106;     /* the places hold round a slow racer too */
    CHECK_EQ_INT(pursuit_speed(&race, &fourth, 5), 0);
}

/* the chase reaches the lane a patrol steers for: the racer is just ahead in its lane, the patrol goes for the one beside */
static void test_steers_beside(void)
{
    road();
    human.ai_speed = human.speed = MPS(40);
    cop.ai_speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    human.node = 103;
    cop.use_matrix = 1;
    cop.road_axes[0] = cop.road_axes[4] = cop.road_axes[8] = 0x10000;
    human.road_lateral = cop.x = 0x60000;                  /* 6 m right of the centre: the right one of the two 4 m lanes */
    ai_manager_tick(&race);
    CHECK_EQ_INT(cop.ai_target_lateral, 0x20000);          /* the middle of the other */
}

/* the speed the patrol gains in one go of the driver */
static int32_t gain(void)
{
    cop.ai_speed = MPS(30), cop.ai_target_speed = MPS(70);
    cop.ai_countdown = 0, cop.on_ground = 1;
    ai_drive(&cop, &race, 0);
    return cop.ai_speed - MPS(30);
}

/* a patrol after a racer that got away from it picks up speed twice as fast as its car's table says */
static void test_picks_up_speed(void)
{
    road();
    race.tick = 3000;
    for (int i = 0; i < 100; i++) cop.ai_speed_table[i] = 0x4000;
    cop.use_matrix = 1;
    cop.road_axes[0] = cop.road_axes[4] = cop.road_axes[8] = 0x10000;
    human.ai_speed = human.speed = MPS(60), human.node = 140;
    const int32_t patrol = gain();
    CHECK_EQ_INT(patrol > 0, 1);
    race.pursuit.target[2] = 1;
    CHECK_EQ_INT(gain(), 2 * patrol);
    human.node = 95;                                       /* ahead of it there is nothing to make up */
    CHECK_EQ_INT(gain(), patrol);
    human.node = 140;
    race.pursuit.target[2] = 0, race.pursuit.sent[2] = 1;  /* called and behind, the same */
    CHECK_EQ_INT(gain(), 2 * patrol);
    race.cops = 1;                                         /* the original's police car */
    CHECK_EQ_INT(gain(), patrol);
}

/* on the road the turn starts from the way the patrol was facing and goes round to the road's */
static void test_turn_seen(void)
{
    road();
    cop.on_ground = 1, cop.progress = 1000;
    cop.road_axes[0] = cop.road_axes[4] = cop.road_axes[8] = 0x10000;
    race.pursuit.target[2] = 1, race.pursuit.swing[2] = 46;
    steps(1);                                              /* the first of the turn */
    ai_model_tick(&cop, &race);
    CHECK_EQ_INT(cop.matrix[8] < -0xf800, 1);              /* backwards, no jump */
    int32_t last = cop.matrix[8], smooth = 1;
    for (int i = 0; i < 45; i++) {
        steps(1);
        ai_model_tick(&cop, &race);
        if (cop.matrix[8] < last - 0x100 || cop.matrix[8] - last > 0x2000) smooth = 0;
        last = cop.matrix[8];
    }
    CHECK_EQ_INT(smooth, 1);
    CHECK_EQ_INT(last > 0xf800, 1);                        /* along the road */
}

/* a patrol coming the other way slows down, waits for a clear stretch and turns round */
static void test_turns_round(void)
{
    reset();
    race.car_count = 4;
    cop.flags_175 = 0x10, cop.ai_speed = -MPS(30);
    human.flags_51a = rival.flags_51a = 4;
    human.ai_speed = human.speed = MPS(40), human.node = 90;
    second.node = 500, rival.node = 600;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(race.pursuit.target[2], 1);
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), 0);        /* braking */
    CHECK_EQ_INT(pursuit_chased(&race, &cop) == NULL, 1);
    human.node = 120;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x10, 0x10);              /* too fast to turn */
    cop.ai_speed = -MPS(1);
    rival.node = 97;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x10, 0x10);              /* the rival is about to pass */
    rival.node = 110;
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x14, 4);
    CHECK_EQ_INT(pursuit_swing(&race, &cop), 0x800000);    /* it faces the way it came */
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), 0);        /* and stands until it has turned */
    steps(22);
    CHECK_EQ_INT(pursuit_swing(&race, &cop) > 0 && pursuit_swing(&race, &cop) < 0x800000, 1);
    steps(23);
    CHECK_EQ_INT(pursuit_swing(&race, &cop), 0);           /* a second and a half */
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2) > MPS(40), 1);
    CHECK_EQ_INT(pursuit_chased(&race, &cop) == &human, 1);
}

/* a car that stays by it does not hold the turn up for ever: four seconds */
static void test_turn_waits_no_longer(void)
{
    reset();
    cop.flags_175 = 0x10;
    human.flags_51a = 4;
    human.ai_speed = human.speed = MPS(40), human.node = 102;
    for (int i = 0; i < 30; i++) pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x10, 0x10);
    pursuit_tick(&race, &cop, 2);
    CHECK_EQ_INT(cop.flags_175 & 0x10, 0);
}

/* let go before it turned, it drives on the way it came */
static void test_turn_called_off(void)
{
    reset();
    cop.flags_175 = 0x10, cop.ai_speed = -MPS(30);
    human.ai_speed = human.speed = MPS(40);
    pursuit_tick(&race, &cop, 2);
    ai_release_cops(&race, 0);
    pursuit_tick(&race, &cop, 2);
    human.ai_speed = 0;
    CHECK_EQ_INT(race.pursuit.target[2], 0);
    CHECK_EQ_INT(pursuit_speed(&race, &cop, 2), -(MPS(30) / 100 * 119));
}
