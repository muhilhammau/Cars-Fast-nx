/* port_config.h -- Cars: Fast as Lightning (Gameloft ANMP, armeabi-v7a) */
#ifndef PORT_CONFIG_H
#define PORT_CONFIG_H

#define PORT_TITLE   "Cars: Fast as Lightning"
#define PORT_NAME    "cars_nx"
#define PORT_PACKAGE "com.gameloft.android.ANMP.GloftCAHM"
#define PORT_BANNER  "Cars: Fast as Lightning NX: Gameloft engine, Android armeabi-v7a"

#define PORT_APK_DEFAULT_NAME "cars.apk"
#define PORT_APK_DESC "Cars: Fast as Lightning (" PORT_PACKAGE ", armeabi-v7a)"
#define PORT_APK_ROLES \
  {.what = "the game", .name = PORT_APK_DEFAULT_NAME, \
   .need = (const char *const[]){ \
       "lib/armeabi-v7a/libCars.so", \
       NULL \
   }, \
   .package = PORT_PACKAGE}

#define PORT_LAUNCHER_START_NOTE \
    "(the first start unpacks the game's native library from the APK)"

/* libCars.so: highest p_vaddr + p_memsz = 20.394.140 bytes; 24 MiB with margin */
#define PORT_SO_REGION_BYTES (24u * 1024 * 1024)

#define RT_IO_READAHEAD       1
#define RT_STDIO_READ_BUF     32768
#define RT_BOOST_WATCH_THREAD 1
#define RT_PAD_MAX_PLAYERS    1
#define RT_GL_CHECK           1

/* TODO paths: data is in <apk folder>/com.gameloft.android.ANMP.GloftCAHM/files
 * (.bar, sounds.glz, ...). Fill RT_PATH_* after reading F_files.md. */


/* data: <root>/sdcard/data/<pkg>/files (see port_path_fixup in cars_glue.c) */
#define RT_PATH_EXTRA_DIRS "sdcard", "sdcard/data", "sdcard/data/" PORT_PACKAGE, "sdcard/data/" PORT_PACKAGE "/files"
#define RT_PATH_TRACE_EXTRA ".bar"
/* Gameloft vox plays through OpenSL ES (libOpenSLES.so is in NEEDED): opensles.c on audout */
#define RT_OPENSLES 1

#endif /* PORT_CONFIG_H */

