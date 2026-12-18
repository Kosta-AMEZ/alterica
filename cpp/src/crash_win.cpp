// On Windows, write crash.txt (what went wrong and where) and crash.dmp next to the game when it
// crashes, so a crash on a player's machine can be traced. Kept apart from raylib, whose names
// clash with windows.h.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <cstring>
#include <string>

static std::string g_crashDir;

static LONG WINAPI onCrash(EXCEPTION_POINTERS* ep) {
  std::string txt = g_crashDir + "crash.txt", dmp = g_crashDir + "crash.dmp";
  HANDLE proc = GetCurrentProcess(), thr = GetCurrentThread();
  HANDLE df = CreateFileA(dmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (df != INVALID_HANDLE_VALUE) {
    MINIDUMP_EXCEPTION_INFORMATION mei{GetCurrentThreadId(), ep, FALSE};
    MiniDumpWriteDump(proc, GetCurrentProcessId(), df, MiniDumpNormal, &mei, nullptr, nullptr);
    CloseHandle(df);
  }
  FILE* f = std::fopen(txt.c_str(), "w");
  if (!f) return EXCEPTION_CONTINUE_SEARCH;
  std::fprintf(f, "Alterica crashed. Exception 0x%08lX at %p\n\n", ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress);
  SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
  SymInitialize(proc, nullptr, TRUE);
  CONTEXT ctx = *ep->ContextRecord;
  STACKFRAME64 sf{};
#if defined(_M_X64) || defined(__x86_64__)
  DWORD machine = IMAGE_FILE_MACHINE_AMD64;
  sf.AddrPC.Offset = ctx.Rip; sf.AddrFrame.Offset = ctx.Rbp; sf.AddrStack.Offset = ctx.Rsp;
#else
  DWORD machine = IMAGE_FILE_MACHINE_I386;
  sf.AddrPC.Offset = ctx.Eip; sf.AddrFrame.Offset = ctx.Ebp; sf.AddrStack.Offset = ctx.Esp;
#endif
  sf.AddrPC.Mode = sf.AddrFrame.Mode = sf.AddrStack.Mode = AddrModeFlat;
  for (int i = 0; i < 48; i++) {
    if (!StackWalk64(machine, proc, thr, &sf, &ctx, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) break;
    DWORD64 a = sf.AddrPC.Offset; if (!a) break;
    char sbuf[sizeof(SYMBOL_INFO) + 256]; SYMBOL_INFO* sym = (SYMBOL_INFO*)sbuf;
    sym->SizeOfStruct = sizeof(SYMBOL_INFO); sym->MaxNameLen = 255;
    DWORD64 disp = 0; IMAGEHLP_LINE64 line{}; line.SizeOfStruct = sizeof line; DWORD ld = 0;
    char mod[MAX_PATH] = "?"; DWORD64 base = SymGetModuleBase64(proc, a);
    if (base) GetModuleFileNameA((HMODULE)base, mod, MAX_PATH);
    const char* mshort = std::strrchr(mod, '\\'); mshort = mshort ? mshort + 1 : mod;
    if (SymFromAddr(proc, a, &disp, sym)) {
      if (SymGetLineFromAddr64(proc, a, &ld, &line)) std::fprintf(f, "%2d  %s  (%s:%lu)\n", i, sym->Name, line.FileName, line.LineNumber);
      else std::fprintf(f, "%2d  %s+0x%llx  [%s]\n", i, sym->Name, (unsigned long long)disp, mshort);
    } else std::fprintf(f, "%2d  %s+0x%llx\n", i, mshort, (unsigned long long)(a - base));
  }
  std::fclose(f);
  return EXCEPTION_CONTINUE_SEARCH;
}

void installCrashHandler(const std::string& dir) { g_crashDir = dir; SetUnhandledExceptionFilter(onCrash); }
#else
#include <string>
void installCrashHandler(const std::string&) {}
#endif
