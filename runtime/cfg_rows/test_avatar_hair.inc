// Character creator test and debug keys (runtime/avatar_hair.c, runtime/avatar_beard.c, runtime/ui/menu.cpp,
// runtime/vk_texture.c): scripted runs, pictures, traces and tuning. Environment only (test_key), never xcx.ini.
CFG_KEY("BEARD_DUMP")              // avatar_beard.c: dump the facial hair components
CFG_KEY("BEARD_FITTEST")           // avatar_beard.c: test fit values for the facial hair styles
CFG_KEY("BEARD_NOFIX")             // avatar_beard.c: leave the components' visible flags alone
CFG_KEY("BEARD_PERF")              // avatar_beard.c: log the facial hair code's timings
CFG_KEY("BEARD_SHOT")              // avatar_beard.c: pictures of the facial hair styles
CFG_KEY("BEARD_TRACE")             // avatar_beard.c: trace the facial hair hooks
CFG_KEY("HAIR_CAP")                // avatar_hair.c: hair cap fix tuning
CFG_KEY("HAIR_FORCE")              // avatar_hair.c: force a hairstyle
CFG_KEY("HAIR_FORWARD")            // avatar_hair.c: fit tuning, forward offset
CFG_KEY("HAIR_LIFT")               // avatar_hair.c: fit tuning, lift
CFG_KEY("HAIR_MODICON")            // avatar_hair.c: 0 keeps the Modify row's color swatch
CFG_KEY("HAIR_MODOPEN")            // avatar_hair.c: open the Modify window at start
CFG_KEY("HAIR_MODTEST")            // avatar_hair.c: test Modify values
CFG_KEY("HAIR_SCALE")              // avatar_hair.c: fit tuning, scale
CFG_KEY("HAIR_SIDE")               // avatar_hair.c: fit tuning, side offset
CFG_KEY("ICON_DUMP_ALL")           // vk_texture.c: with XCX_ICON_DUMP, dump every icon sheet upload
