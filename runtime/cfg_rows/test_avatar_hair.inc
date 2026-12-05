// Character creator test and debug keys (runtime/avatar_hair.c, runtime/avatar_beard.c, runtime/ui/menu.cpp,
// runtime/vk_texture.c): scripted runs, pictures, traces and tuning. Environment only (test_key), never xcx.ini.
CFG_KEY("BEARD_DUMP")              // avatar_beard.c: dump the facial hair components
CFG_KEY("BEARD_FITTEST")           // avatar_beard.c: test fit values for the facial hair styles
CFG_KEY("BEARD_NOFIX")             // avatar_beard.c: leave the components' visible flags alone
CFG_KEY("BEARD_PERF")              // avatar_beard.c: log the facial hair code's timings
CFG_KEY("BEARD_SHOT")              // avatar_beard.c: pictures of the facial hair styles
CFG_KEY("BEARD_TRACE")             // avatar_beard.c: trace the facial hair hooks
