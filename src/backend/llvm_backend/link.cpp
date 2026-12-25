#include "backend/llvm_backend/link.h"

#include "lld/Common/Driver.h"
#include "llvm/Support/raw_ostream.h"

#include <string>
#include <vector>

LLD_HAS_DRIVER(coff)

namespace myc {

bool linkToExecutable(const std::string& objPath,
                      const std::string& exePath) {
    std::vector<std::string> argStrings = {
        "lld-link",
        objPath,
        "/OUT:" + exePath,
        "/SUBSYSTEM:CONSOLE",
        "/DEFAULTLIB:msvcrt.lib",
        "/DEFAULTLIB:legacy_stdio_definitions.lib",
        "/ENTRY:mainCRTStartup",
        "/NOLOGO",
    };

    std::vector<const char*> args;
    args.reserve(argStrings.size());
    for (auto& s : argStrings) args.push_back(s.c_str());

    return lld::coff::link(args,
                           llvm::outs(),
                           llvm::errs(),
                           /*exitEarly=*/false,
                           /*disableOutput=*/false);
}

} // namespace myc