// SPDX-License-Identifier: GPL-3.0-or-later
#include <Langulus/CAPI/Flow.h>
#include <Langulus/Code.hpp>
#include <Langulus/Verbs/Do.hpp>
#include <Langulus/Annies/Functional/Compare.hpp>
#include <exception>

using namespace Langulus;

bool LangulusFlowParse(const char* code, size_t size, bool optimize, LangulusMany* output) try {
   if (not code or not output) {
      Logger::Error("LangulusFlowParse requires a source buffer and an output container");
      return false;
   }
   *reinterpret_cast<Many*>(output) = Flow::Code(Token {code, size}).Parse(optimize);
   return true;
}
catch (const Exception&) {
   Logger::Error("Could not parse Flow code from C");
   return false;
}
catch (const std::exception& e) {
   Logger::Error("Could not parse Flow code from C: ", e.what());
   return false;
}

bool LangulusFlowExecute(LangulusMany* script, const LangulusMany* context, LangulusMany* output) try {
   if (not script or not output or script == output or context == script or context == output) {
      Logger::Error("LangulusFlowExecute requires distinct script and output containers and a distinct optional context");
      return false;
   }
   const auto& flow = *reinterpret_cast<Many const*>(script);
   const Many empty;
   const auto& environment = context ? *reinterpret_cast<Many const*>(context) : empty;
   Many result;
   bool skipVerbs = false;
   if (not Flow::Execute(flow, environment, result, false, skipVerbs, true)) {
      Logger::Error("Could not execute Flow script from C");
      return false;
   }

   *reinterpret_cast<Many*>(output) = Move(result);
   return true;
}
catch (const Exception&) {
   Logger::Error("Could not execute Flow script from C");
   return false;
}
catch (const std::exception& e) {
   Logger::Error("Could not execute Flow script from C: ", e.what());
   return false;
}
