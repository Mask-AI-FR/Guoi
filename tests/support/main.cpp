#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#ifdef __SANITIZE_ADDRESS__
// For the memory check on GitHub: bamboui opens each font once and keeps it
// until the program ends. Everything else that is forgotten still counts.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() { return "leak:hb_font_create\n"; }
#endif
