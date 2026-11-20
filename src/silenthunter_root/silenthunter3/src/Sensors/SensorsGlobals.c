/* SensorsGlobals.c -- the two uninitialised sensor globals of piece C.
 *
 * In sh3.exe they are communal (COMDEF) symbols placed by the linker in the commons area of
 * .bss (0x631110 / 0x631114).  Only C emits uninitialised file-scope objects as commons (C++
 * gives them a .bss definition in the defining object), so they come from a C object.  Nothing
 * else in sh3.exe references them; Sensors.cpp uses them through extern "C" declarations.
 * The file name is an assumption.
 */
float g_fSensorLight;   /* 0x631110 ambient light level used by the visual sensors */
float g_fSensorDt;      /* 0x631114 time step of the last sensor update */
