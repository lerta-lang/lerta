// The compiler's LLVM: compiles the IR that the compiler writes, and the C, Objective-C and IR
// files linked with a program, as clang compiles them, and links, in the compiler's own process,
// which loads this library only when it builds (runtime/llvm.c). Its functions take and give plain
// C values, so that it needs nothing of the runtime's.
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "clang/Basic/Diagnostic.h"
#include "clang/Basic/DiagnosticOptions.h"
#include "clang/CodeGen/CodeGenAction.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/Driver.h"
#include "clang/Driver/DriverDiagnostic.h"
#include "clang/Driver/Tool.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/CompilerInvocation.h"
#include "clang/Frontend/TextDiagnosticPrinter.h"
#include "lld/Common/Driver.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/Config/llvm-config.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/CrashRecoveryContext.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Process.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/thread.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/TargetParser/Triple.h"
#include "llvm/Transforms/IPO/ThinLTOBitcodeWriter.h"

#if defined(_WIN32)
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

using namespace llvm;

// The linker of the host, the only system that the library links for: lld picks it by the name of
// its first argument, as ld.lld with `-m i386pep` or the like for MinGW.
#if defined(_WIN32)
LLD_HAS_DRIVER(mingw)
const lld::DriverDef LINKERS[] = {{lld::MinGW, &lld::mingw::link}};
#elif defined(__APPLE__)
LLD_HAS_DRIVER(macho)
const lld::DriverDef LINKERS[] = {{lld::Darwin, &lld::macho::link}};
#else
LLD_HAS_DRIVER(elf)
const lld::DriverDef LINKERS[] = {{lld::Gnu, &lld::elf::link}};
#endif

// The targets of the hosts, which the library builds for, and the only ones in llvm-prebuilt's archives.
#define INITIALIZE(target)                 \
  LLVMInitialize##target##TargetInfo();    \
  LLVMInitialize##target##Target();        \
  LLVMInitialize##target##TargetMC();      \
  LLVMInitialize##target##AsmParser();     \
  LLVMInitialize##target##AsmPrinter();

#define DECLARE(target)                                \
  extern "C" void LLVMInitialize##target##TargetInfo(); \
  extern "C" void LLVMInitialize##target##Target();     \
  extern "C" void LLVMInitialize##target##TargetMC();   \
  extern "C" void LLVMInitialize##target##AsmParser();  \
  extern "C" void LLVMInitialize##target##AsmPrinter();

DECLARE(X86)
DECLARE(AArch64)

static void initialize_targets() {
  static std::once_flag once;
  std::call_once(once, [] {
    INITIALIZE(X86)
    INITIALIZE(AArch64)
  });
}

namespace {

// What every module of a build is compiled for.
struct Options {
  Triple triple;
  std::string cpu;
  std::string features;
  bool optimize;
};

// clang's for a program: position-independent code, as it gives executables by default, but on
// Windows, where it leaves the model to the target.
std::optional<Reloc::Model> relocation_model(const Triple &triple) {
  if (triple.isOSWindows()) return std::nullopt;
  return Reloc::PIC_;
}

std::unique_ptr<TargetMachine> target_machine(const Options &options, std::string &error) {
  const Target *target = TargetRegistry::lookupTarget(options.triple, error);
  if (target == nullptr) return nullptr;
  TargetOptions target_options;
  // As clang has it, rather than the old .ctors.
  target_options.UseInitArray = true;
  CodeGenOptLevel level = options.optimize ? CodeGenOptLevel::Default : CodeGenOptLevel::None;
  return std::unique_ptr<TargetMachine>(target->createTargetMachine(
      options.triple, options.cpu, options.features, target_options,
      relocation_model(options.triple), std::nullopt, level));
}

// clang's tuning at -O2.
PipelineTuningOptions tuning(bool optimize) {
  PipelineTuningOptions tuning;
  tuning.LoopUnrolling = optimize;
  tuning.LoopInterleaving = optimize;
  tuning.LoopVectorization = optimize;
  tuning.SLPVectorization = optimize;
  return tuning;
}

// As `clang -c` compiles a .ll: with optimization, into ThinLTO's bitcode, which the link
// optimizes further (`-O2 -flto=thin`); without, into an object. An empty string if it succeeds.
std::string compile(const char *ir_path, const char *object_path, const Options &options) {
  LLVMContext context;
  SMDiagnostic diagnostic;
  std::unique_ptr<Module> module = parseIRFile(ir_path, diagnostic, context);
  std::string error;
  raw_string_ostream error_stream(error);
  if (!module) {
    diagnostic.print("lerta", error_stream);
    return error;
  }
  // As clang does, so that IR that is wrong is an error rather than a crash.
  if (verifyModule(*module, &error_stream)) return error;
  std::unique_ptr<TargetMachine> machine = target_machine(options, error);
  if (!machine) return error;
  module->setTargetTriple(options.triple);
  module->setDataLayout(machine->createDataLayout());

  std::error_code code;
  raw_fd_ostream output(object_path, code, sys::fs::OF_None);
  if (code) return std::string(object_path) + ": " + code.message();

  LoopAnalysisManager loops;
  FunctionAnalysisManager functions;
  CGSCCAnalysisManager cgscc;
  ModuleAnalysisManager modules;
  PassBuilder builder(machine.get(), tuning(options.optimize));
  builder.registerModuleAnalyses(modules);
  builder.registerCGSCCAnalyses(cgscc);
  builder.registerFunctionAnalyses(functions);
  builder.registerLoopAnalyses(loops);
  builder.crossRegisterProxies(loops, functions, cgscc, modules);

  if (options.optimize) {
    ModulePassManager passes = builder.buildThinLTOPreLinkDefaultPipeline(OptimizationLevel::O2);
    passes.addPass(ThinLTOBitcodeWriterPass(output, nullptr));
    passes.run(*module, modules);
  } else {
    ModulePassManager passes = builder.buildO0DefaultPipeline(OptimizationLevel::O0);
    passes.run(*module, modules);
    legacy::PassManager codegen;
    TargetLibraryInfoImpl library_info(options.triple);
    codegen.add(new TargetLibraryInfoWrapperPass(library_info));
    codegen.add(createTargetTransformInfoWrapperPass(machine->getTargetIRAnalysis()));
    if (machine->addPassesToEmitFile(codegen, output, nullptr, CodeGenFileType::ObjectFile)) {
      return "the target cannot write an object file";
    }
    codegen.run(*module);
  }
  output.close();
  if (output.has_error()) return std::string(object_path) + ": " + output.error().message();
  return error;
}

// The arguments, with the linker's name first, that clang's driver gives lld for a link of `args`,
// or none if the driver fails, after it has written why. The arguments' strings live as long as the
// driver does, which is to the end of the process.
std::optional<std::vector<const char *>> linker_arguments(int64_t count, const char *const *args) {
  static clang::DiagnosticOptions options;
  static clang::TextDiagnosticPrinter printer(errs(), options);
  static clang::DiagnosticsEngine diagnostics(new clang::DiagnosticIDs(), options, &printer, false);
  static clang::driver::Driver driver("clang", sys::getDefaultTargetTriple(), diagnostics);
  diagnostics.Reset();
  // Its warnings are about the arguments that the compiler chose, such as which GCC installation
  // it would pick on Linux, which the user cannot act on.
  diagnostics.setIgnoreAllWarnings(true);

  // The driver checks that the linker it names is there, though it only reads its arguments here:
  // this process's executable is.
  static std::string ld_path = "--ld-path=" + sys::fs::getMainExecutable(nullptr, nullptr);
  std::vector<const char *> driver_args = {"clang", "-fuse-ld=lld", ld_path.c_str()};
  driver_args.insert(driver_args.end(), args, args + count);
  clang::driver::Compilation *compilation = driver.BuildCompilation(driver_args);
  if (compilation == nullptr || compilation->containsError()) return std::nullopt;
  for (const clang::driver::Command &job : compilation->getJobs()) {
    if (!job.getCreator().isLinkJob()) continue;
    bool is_darwin = compilation->getDefaultToolChain().getTriple().isOSDarwin();
    std::vector<const char *> linker_args = {is_darwin ? "ld64.lld" : "ld.lld"};
    linker_args.insert(linker_args.end(), job.getArguments().begin(), job.getArguments().end());
    return linker_args;
  }
  errs() << "lerta: clang's driver gives no link\n";
  return std::nullopt;
}

// The stack of each thread of run_in_parallel: that of glibc's threads, which clang's parser needs
// for code nested deep, as in the runtime; musl gives its threads 128 KB.
constexpr std::optional<unsigned> THREAD_STACK_SIZE = 8 * 1024 * 1024;

// Runs `task` for each index below `count`, on as many threads as there are CPUs; whether it
// succeeds for all. No more are started after one has failed.
bool run_in_parallel(int64_t count, const std::function<bool(int64_t)> &task) {
  std::atomic<int64_t> next{0};
  std::atomic<bool> failed{false};
  auto worker = [&] {
    for (int64_t i; !failed && (i = next++) < count;) {
      if (!task(i)) failed = true;
    }
  };
  unsigned thread_count = std::max(1u, std::thread::hardware_concurrency());
  std::vector<llvm::thread> threads;
  for (unsigned i = 0; i < thread_count && i < (unsigned)count; i++) {
    threads.emplace_back(THREAD_STACK_SIZE, worker);
  }
  for (llvm::thread &thread : threads) thread.join();
  return !failed;
}

// Whether LLVM has had a fatal error on this thread since the file or the link that it works on
// began, rather than a crash, after which a build without `--clang` tells of it.
thread_local bool had_fatal_error = false;

// Why LLVM stopped on `what`, a file or the link, after its context recovered: a fatal error, as
// LLVM has on attributes of Apple's own that Xcode's clang writes, or a crash.
std::string stopped_message(const std::string &what) {
  if (!had_fatal_error) return "lerta: LLVM crashed on " + what + "\n";
  return "lerta: LLVM stopped on " + what + "; IR or bitcode of Xcode's clang may need --clang\n";
}

// Reports a fatal error of LLVM, as clang's compiler does, and ends the context that recovers from
// it, rather than the process. A thread of lld's, as those of ThinLTO, has no such context, and the
// process ends there, after telling of `--clang` itself.
void end_on_fatal_error(void *, const char *message, bool) {
  errs() << "LLVM ERROR: " << message << "\n";
  had_fatal_error = true;
  if (!CrashRecoveryContext::GetCurrent()) errs() << stopped_message("the link");
  // Without the context, without the cleanup of the process, which may run under lld's other
  // threads.
  sys::Process::Exit(1, true);
}

// What clang's compiler writes: with `-flto=thin`, bitcode, which the link optimizes further;
// without, an object; with `-S -emit-llvm`, IR as text, from which the compiler reads what clang
// gives a function (see probe_ir in compiler/runtime_cache.lerta). Null for any other.
std::unique_ptr<clang::FrontendAction> emit_action(const clang::CompilerInvocation &invocation) {
  switch (invocation.getFrontendOpts().ProgramAction) {
  case clang::frontend::EmitBC:
    return std::make_unique<clang::EmitBCAction>();
  case clang::frontend::EmitObj:
    return std::make_unique<clang::EmitObjAction>();
  case clang::frontend::EmitLLVM:
    return std::make_unique<clang::EmitLLVMAction>();
  default:
    return nullptr;
  }
}

// A flag among `options` that only a process of clang's compiler acts on, which this one would
// ignore, or empty: an option of LLVM, which `-mllvm` gives, or the driver for a flag such as
// `-moutline`, or a plugin. LLVM's options are the process's, and files compile at once, so that
// one cannot be given to a file alone.
std::string ignored_flag(const clang::FrontendOptions &options) {
  if (!options.LLVMArgs.empty()) return "-mllvm " + options.LLVMArgs[0];
  if (!options.Plugins.empty() || !options.AddPluginActions.empty()) return "a plugin";
  return "";
}

// Compiles as `clang` does with `args`: clang's driver works out the arguments of its compiler, as
// a process of clang's compiler would take them, and this process compiles with them. Its messages
// go to `stream`, and the file that it compiles to `input`; whether it succeeds.
bool compile_jobs(ArrayRef<const char *> args, raw_ostream &stream, std::string &input) {
  clang::DiagnosticOptions options;
  // The messages go to stderr later, which colors them only if it is a terminal.
  bool colors = errs().has_colors();
  options.setShowColors(colors ? clang::ShowColorsKind::On : clang::ShowColorsKind::Off);
  clang::TextDiagnosticPrinter printer(stream, options);
  clang::DiagnosticsEngine diagnostics(new clang::DiagnosticIDs(), options, &printer, false);
  // On Linux clang's driver warns of which GCC installation future releases would pick, which the
  // user cannot act on. Unlike linker_arguments, which ignores all the driver's warnings, it ignores
  // only this one, as the others here are about the user's arguments.
  diagnostics.setSeverity(clang::diag::warn_drv_gcc_install_dir_libstdcxx,
                          clang::diag::Severity::Ignored, clang::SourceLocation());
  clang::driver::Driver driver("clang", sys::getDefaultTargetTriple(), diagnostics);
  std::vector<const char *> driver_args = {"clang"};
  driver_args.insert(driver_args.end(), args.begin(), args.end());
  std::unique_ptr<clang::driver::Compilation> compilation(driver.BuildCompilation(driver_args));
  if (!compilation || compilation->containsError()) return false;
  for (const clang::driver::Command &job : compilation->getJobs()) {
    // A process of clang's compiler takes them after `-cc1`.
    ArrayRef<const char *> compiler_args = ArrayRef(job.getArguments()).drop_front();
    auto invocation = std::make_shared<clang::CompilerInvocation>();
    if (!clang::CompilerInvocation::CreateFromArgs(*invocation, compiler_args, diagnostics)) {
      return false;
    }
    // The driver has a process of clang's compiler leave its memory for the system to free as it
    // ends, which this one does not.
    invocation->getFrontendOpts().DisableFree = false;
    input = invocation->getFrontendOpts().Inputs[0].getFile();
    std::string ignored = ignored_flag(invocation->getFrontendOpts());
    if (!ignored.empty()) {
      stream << "lerta: the compiler's LLVM does not take " << ignored << " of the flags; build "
                "with --clang\n";
      return false;
    }
    std::unique_ptr<clang::FrontendAction> action = emit_action(*invocation);
    if (!action) {
      stream << "lerta: clang's driver gives a compilation other than into an object or IR; build "
                "with --clang\n";
      return false;
    }
    clang::CompilerInstance compiler(invocation);
    // A printer of its own, as clang's compiler has, which counts its own warnings, not the
    // driver's.
    compiler.createDiagnostics(new clang::TextDiagnosticPrinter(stream, options), true);
    // Where it counts the warnings and errors.
    compiler.setVerboseOutputStream(stream);
    if (!compiler.ExecuteAction(*action)) return false;
  }
  return true;
}

// compile_jobs, recovering from LLVM's fatal errors and crashes, which end the process otherwise,
// as clang's compiler does; lerta_llvm_compile_files enables the recovery. Its messages go to
// `messages`; whether it succeeds.
bool compile_file(ArrayRef<const char *> args, std::string &messages) {
  raw_string_ostream stream(messages);
  std::string input = "a file";
  bool compiled = false;
  had_fatal_error = false;
  if (CrashRecoveryContext().RunSafely([&] { compiled = compile_jobs(args, stream, input); })) {
    return compiled;
  }
  stream << stopped_message(input);
  return false;
}

char *copy(const std::string &text) { return strdup(text.c_str()); }

}  // namespace

// What `clang --version` of its LLVM prints first: its version and the triple that it builds for
// without a target, as `clang version 23.1.4` and `Target: x86_64-apple-darwin24.6.0`, which the
// compiler reads as it reads clang's.
EXPORT const char *lerta_llvm_version(void) {
  static const std::string text =
      "clang version " LLVM_VERSION_STRING "\nTarget: " + sys::getDefaultTargetTriple() + "\n";
  return text.c_str();
}

// Compiles each of `count` IR files into the object file of the same index, on as many threads as
// there are CPUs, for the triple, the CPU and its features. NULL if all succeed, else the error of
// the first that failed, which lerta_llvm_free frees; no more are started after one has failed.
EXPORT char *lerta_llvm_compile(int64_t count, const char *const *ir_paths,
                                const char *const *object_paths, const char *triple,
                                const char *cpu, const char *features, bool optimize) {
  initialize_targets();
  Options options{Triple(triple), cpu, features, optimize};
  std::mutex failure_lock;
  std::string failure;
  bool succeeded = run_in_parallel(count, [&](int64_t i) {
    std::string error = compile(ir_paths[i], object_paths[i], options);
    if (error.empty()) return true;
    std::lock_guard<std::mutex> lock(failure_lock);
    if (failure.empty()) failure = error;
    return false;
  });
  return succeeded ? nullptr : copy(failure);
}

// Compiles files as clang does with each of `count` lists of arguments, given one after another in
// `args`, with their lengths in `arg_counts`, on as many threads as there are CPUs. Writes the
// messages of each to stderr once it ends; 0 if all succeed. No more are started after one has
// failed.
EXPORT int lerta_llvm_compile_files(int64_t count, const int64_t *arg_counts,
                                    const char *const *args) {
  initialize_targets();
  std::vector<int64_t> starts = {0};
  for (int64_t i = 0; i < count; i++) starts.push_back(starts.back() + arg_counts[i]);
  std::mutex output_lock;
  // The recovery takes over the signals of crashes, and so only while the files compile.
  CrashRecoveryContext::Enable();
  ScopedFatalErrorHandler fatal_errors(end_on_fatal_error);
  bool succeeded = run_in_parallel(count, [&](int64_t i) {
    std::string messages;
    bool compiled = compile_file(ArrayRef(args + starts[i], (size_t)arg_counts[i]), messages);
    std::lock_guard<std::mutex> lock(output_lock);
    errs() << messages;
    return compiled;
  });
  CrashRecoveryContext::Disable();
  return succeeded ? 0 : 1;
}

// Links as clang links, given `args`, its arguments, with lld in this process. Writes the messages
// of clang's driver and of lld to stderr; 0 if the link succeeds.
EXPORT int lerta_llvm_link(int64_t count, const char *const *args) {
  std::optional<std::vector<const char *>> linker_args = linker_arguments(count, args);
  if (!linker_args) return 1;
  // lld ends the process when it fails, unless it runs in a context that recovers, which takes
  // over the signals of crashes, and so only while it links.
  CrashRecoveryContext::Enable();
  lld::Result result;
  {
    ScopedFatalErrorHandler fatal_errors(end_on_fatal_error);
    had_fatal_error = false;
    result = lld::lldMain(*linker_args, outs(), errs(), LINKERS);
  }
  CrashRecoveryContext::Disable();
  // It cannot run again after it has recovered, as from LLVM's fatal errors of the link time
  // optimization.
  if (!result.canRunAgain) errs() << stopped_message("the link");
  return result.retCode;
}

EXPORT void lerta_llvm_free(char *text) { free(text); }
