///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include <Langulus/Logger.hpp>
#include <Langulus/Temporal.hpp>
#include <Langulus/Any.hpp>
#include <Langulus/SerializeText.hpp>
#include <Langulus/SerializeBytes.hpp>

#include <Langulus/Verbs/Do.hpp>
#include <Langulus/Verbs/Select.hpp>
#include <Langulus/Verbs/Associate.hpp>
#include <Langulus/Verbs/Create.hpp>
#include <Langulus/Verbs/Catenate.hpp>
#include <Langulus/Verbs/Conjunct.hpp>
#include <Langulus/Verbs/Interpret.hpp>
#include <Langulus/Verbs/Compare.hpp>
#include <Langulus/Verbs/Equal.hpp>
#include <Langulus/Verbs/Lower.hpp>
#include <Langulus/Verbs/Greater.hpp>
#include <Langulus/Verbs/Multiply.hpp>

#include <Langulus/Utils/ASCII.hpp>

#include <Langulus/Annies/Functional/Compare.hpp>
#include <Langulus/Annies/Functional/Insert.hpp>
#include <Langulus/Annies/Functional/Remove.hpp>
#include <Langulus/Annies/Functional/Assign.hpp>
#include <Langulus/Annies/Functional/Deepen.hpp>

#if LANGULUS_COMPILER(WASM)
   #include <string>
#endif

using namespace Langulus;
using namespace Langulus::Flow;


#define LglsVerboseEnabled 1
#include <Langulus/Logger/ToggleVerbose.hpp>

#define LglsVerboseFlow(...) \
   LglsVerbose(Flow, "Flow::Code: ", Logger::PushCyan, __VA_ARGS__ \
      , Logger::Pop, " at ", progress, ": " \
      , Logger::NewLine, "{", Logger::PushGreen, Logger::Underline \
      , input. LeftOf(progress).Replace('\n', "\\n"), Logger::PopAndPushWhite \
      , input.RightOf(progress).Replace('\n', "\\n"), Logger::Pop, '}')

#define LglsVerboseFlowScoped(...) \
   LglsVerboseScoped(Flow, "Flow::Code: ", Logger::PushCyan, __VA_ARGS__ \
      , Logger::Pop, " at ", progress, ": " \
      , Logger::NewLine, "{", Logger::PushGreen, Logger::Underline \
      , input. LeftOf(progress).Replace('\n', "\\n"), Logger::PopAndPushWhite \
      , input.RightOf(progress).Replace('\n', "\\n"), Logger::Pop, '}')

#define LglsFlowError(...) \
   LglsError("Flow::Code: ", Logger::PushDarkYellow, __VA_ARGS__ \
      , Logger::Pop, " at ", progress, ": " \
      , Logger::NewLine, "{", Logger::PushDarkYellow, Logger::Underline \
      , input. LeftOf(progress).Replace('\n', "\\n"), Logger::Pop \
      , input.RightOf(progress).Replace('\n', "\\n"), '}');


namespace
{
   /// Get operator definition by ID                                          
   constexpr ::std::string_view GetOperatorToken(Serial::Operator op) {
      switch(op) {
      case Serial::Operator::OpenScope       : return Serial::OpenScope       .Token;
      case Serial::Operator::CloseScope      : return Serial::CloseScope      .Token;
      case Serial::Operator::OpenScopeAlt    : return Serial::OpenScopeAlt    .Token;
      case Serial::Operator::CloseScopeAlt   : return Serial::CloseScopeAlt   .Token;
      case Serial::Operator::OpenCode        : return Serial::OpenCode        .Token;
      case Serial::Operator::CloseCode       : return Serial::CloseCode       .Token;
      case Serial::Operator::OpenComment     : return Serial::OpenComment     .Token;
      case Serial::Operator::CloseComment    : return Serial::CloseComment    .Token;
      case Serial::Operator::OpenLineComment : return Serial::OpenLineComment .Token;
      case Serial::Operator::CloseLineComment: return Serial::CloseLineComment.Token;
      case Serial::Operator::OpenString      : return Serial::OpenString      .Token;
      case Serial::Operator::CloseString     : return Serial::CloseString     .Token;
      case Serial::Operator::OpenStringAlt   : return Serial::OpenStringAlt   .Token;
      case Serial::Operator::CloseStringAlt  : return Serial::CloseStringAlt  .Token;
      case Serial::Operator::OpenCharacter   : return Serial::OpenCharacter   .Token;
      case Serial::Operator::CloseCharacter  : return Serial::CloseCharacter  .Token;
      case Serial::Operator::OpenByte        : return Serial::OpenByte        .Token;
      case Serial::Operator::CloseByte       : return Serial::CloseByte       .Token;
      case Serial::Operator::SelectIdea      : return Serial::SelectIdea      .Token;
      case Serial::Operator::SelectThing     : return Serial::SelectThing     .Token;
      case Serial::Operator::Future          : return Serial::Future          .Token;
      case Serial::Operator::Past            : return Serial::Past            .Token;
      case Serial::Operator::Null            : return Serial::Null            .Token;
      case Serial::Operator::Escape          : return Serial::Escape          .Token;
      case Serial::Operator::Mass            : return Serial::Mass            .Token;
      case Serial::Operator::Rate            : return Serial::Rate            .Token;
      case Serial::Operator::Time            : return Serial::Time            .Token;
      case Serial::Operator::Precedence      : return Serial::Precedence      .Token;
      case Serial::Operator::And             : return Serial::And             .Token;
      case Serial::Operator::AndUnordered    : return Serial::AndUnordered    .Token;
      case Serial::Operator::Namespace       : return Serial::Namespace       .Token;
      case Serial::Operator::Pair            : return Serial::Pair            .Token;
      case Serial::Operator::Or              : return Serial::Or              .Token;
      default: return "";
      }
   }

   /// Check if the Code container begins with special elements, such as      
   /// special characters or escape sequences, like colors                    
   ///   @return true if the first symbol is special                          
   /*bool StartsWithSpecial(Code const& code) noexcept {
      auto const& letter = code[0];
      return letter > 0 and letter < 32;
   }*/

   /// Check if the Code container begins with skippable elements, such as    
   /// tabs or spaces, comment blocks, or special character sequences.        
   ///   @return the number of skippable characters                           
   bool StartsWithSkippable(Code const& code) noexcept {
      if (code.IsEmpty())
         return false;

      if (*code <= 32 or *code >= 127)
         return true;

      return code.StartsWith(Serial::OpenComment.Token)
          or code.StartsWith(Serial::OpenLineComment.Token);
   }

   /// Check if the Code container begins with skippable elements             
   ///   @return true if the first symbol is a spacer                         
   /*LANGULUS(INLINED)
   bool Code::EndsWithSkippable() const noexcept {
      if (IsEmpty())
         return false;
      const auto last = *GetAt(-1);
      return last > 0 and last <= 32;
   }*/

   /// Check if the Code container begins with a letter or underscore         
   ///   @return true if the first symbol is a letter/underscore              
   bool StartsWithLetter(Code const& code) noexcept {
      if (code.IsEmpty())
         return false;

      return IsAlphabetical(*code);
   }

   /// Check if the Code container ends with a letter or underscore           
   ///   @return true if the last symbol is a letter/underscore               
   /*bool EndsWithLetter(Code const& code) noexcept {
      if (code.IsEmpty())
         return false;

      return IsAlphabetical(code[Index::Last]);
   }*/

   /// Check if the Code container begins with a number                       
   ///   @return true if the first symbol is a number                         
   bool StartsWithDigit(Code const& code) noexcept {
      if (code.IsEmpty())
         return false;

      return IsNumerical(*code);
   }

   /// Check if the Code container ends with a number                         
   ///   @return true if the last symbol is a number                          
   /*bool EndsWithDigit(Code const& code) noexcept {
      if (code.IsEmpty())
         return false;

      return IsNumerical(code[Index::Last]);
   }*/

   /// Check if the code container begins with a Serial::Operator             
   ///   @return true if the operator matches                                 
   bool StartsWithOperator(Code const& code, Serial::Operator op) noexcept {
      const Code token = RTTI::IsolateOperator(GetOperatorToken(op));
      const size_t size = token.GetCount();
      if (not size or code.GetCount() < size)
         return false;

      const size_t matches = code.MatchesExt(token, [](char c1, char c2) noexcept {//TODO make this work without wrapping everything in heap-based containers
         return ::std::tolower(c1) == ::std::tolower(c2);
      });
      if (matches != size)
         return false;

      // In order for the match to be valid, it must transition from    
      // operator -> non-operator, or non-operator -> operator          
      const Code remainder = code.RightOf(size);
      if (not remainder)
         return true;      // Counts as transition as well              

      return (IsOperator(token[Index::Last]) /*and not IsOperator(remainder[Index::First])*/)
      or (not IsOperator(token[Index::Last]) and     (StartsWithSkippable(remainder) or IsOperator(remainder[Index::First])));
   }




   /// Parser for unknown expressions                                         
   /// An unknown-expressions will be scanned to figure what it contains      
   struct UnknownParser {
      static auto Parse(Code const&, Many&, Real, bool optimize) -> size_t;
   };

   /// Parser for keyword expressions                                         
   /// A key-expression is any expression that begins with a letter           
   struct KeywordParser {
      static auto Parse(Code const&, Many&, bool allowCharge = true) -> size_t;
      static bool Peek(Code const&) noexcept;
      static auto Isolate(Code const&) noexcept -> Token;
      #if LANGULUS_FEATURE(MANAGED_REFLECTION)
         static auto Disambiguate(size_t, Code const&, Token const&) -> RTTI::Inner::Definition const*;
      #endif
   };

   /// Parser for skipping expressions                                        
   /// A skip-expression is any that begins with escapes, tabs, or spaces     
   struct SkippedParser {
      static auto Parse(Code const&) -> size_t;
      static bool Peek(Code const&) noexcept;
   };

   /// Parser for number expressions                                          
   /// A num-expression is any that begins with a digit, a minus              
   /// followed by a digit, or a dot followed by a digit                      
   struct NumberParser {
      static auto Parse(Code const&, Many&) -> size_t;
      static bool Peek(Code const&) noexcept;
   };

   /// Parser for operators                                                   
   /// An op-expression is one matching the built-in ones, or one matching    
   /// one in reflected verb database, where LHS is not DMeta or VMeta        
   struct OperatorParser {
      static auto Parse(Serial::Operator, Code const&, Many&, Real, bool optimize) -> size_t;
      static auto PeekBuiltin(Code const&) noexcept -> Serial::Operator;
      static auto Peek(Code const&) noexcept -> Serial::Operator;
      static auto Isolate(Code const&) noexcept -> Token;

   private:
      static auto ParseContent(Serial::Operator, Code const&, Many&, bool optimize) -> size_t;
      static auto ParseString(Serial::Operator, Code const&, Many&) -> size_t;
      static auto ParseBytes(Code const&, Many&) -> size_t;
      static auto ParseKeyword(Serial::Operator, Code const&, Many&) -> size_t;
      static auto ParsePhase(Serial::Operator, Many&) -> size_t;
      static auto ParseReflected(Verb&, Code const&, Many&, bool optimize) -> size_t;

      static void InsertContent(Many&, Many&);
   };

   /// Parser for chargers                                                    
   /// A charge-expression is any operator *^@! after a DMeta or VMeta        
   struct ChargeParser {
      static auto Parse(Code const&, Charge&) -> size_t;
      static auto Peek(Code const&) noexcept -> Serial::Operator;
   };
}

using namespace Langulus::Flow;

/// Parse code                                                                
///   @param optimize whether or not to precompute anything that is           
///      computable at compile-time.                                          
///   @return the parsed flow                                                 
Many Code::Parse(bool optimize) const {
   // Make sure that all default tags are registered before parsing   
   (void)MetaTagOf<Tags::Logger>();
   (void)MetaTagOf<Tags::Count>();
   (void)MetaTagOf<Tags::Name>();
   (void)MetaTagOf<Tags::Path>();
   (void)MetaTagOf<Tags::Data>();
   (void)MetaTagOf<Tags::Index>();
   (void)MetaTagOf<Tags::Context>();
   (void)MetaTagOf<Tags::Tag>();
   (void)MetaTagOf<Tags::State>();
   (void)MetaTagOf<Tags::Child>();
   (void)MetaTagOf<Tags::Parent>();
   (void)MetaTagOf<Tags::Clipboard>();
   (void)MetaTagOf<Tags::Color>();
   (void)MetaTagOf<Tags::Smallest>();
   (void)MetaTagOf<Tags::Largest>();
   (void)MetaTagOf<Tags::Input>();
   (void)MetaTagOf<Tags::Output>();
   (void)MetaTagOf<Tags::Mass>();
   (void)MetaTagOf<Tags::Rate>();
   (void)MetaTagOf<Tags::Time>();
   (void)MetaTagOf<Tags::Precedence>();

   // Make sure that all default types are registered before parsing 
   (void)MetaDataOf<Index::At>();
   (void)MetaDataOf<Temporal>();
   (void)MetaDataOf<Time>();
   (void)MetaDataOf<Code>();

   // Make sure that all default constants are registered            
   /*(void)MetaOf<Constants::Yes>();
   (void)MetaOf<Constants::No>();
   (void)MetaOf<Constants::True>();
   (void)MetaOf<Constants::False>();
   (void)MetaOf<Constants::Null>();
   (void)MetaOf<Constants::Nothing>();*/

   // Make sure that all default verbs are registered before parsing 
   (void)MetaVerbOf<Verbs::Do>();
   (void)MetaVerbOf<Verbs::Select>();
   (void)MetaVerbOf<Verbs::Associate>();
   (void)MetaVerbOf<Verbs::Create>();
   (void)MetaVerbOf<Verbs::Catenate>();
   (void)MetaVerbOf<Verbs::Conjunct>();
   (void)MetaVerbOf<Verbs::Interpret>();
   (void)MetaVerbOf<Verbs::Compare>();
   (void)MetaVerbOf<Verbs::Equal>();
   (void)MetaVerbOf<Verbs::Lower>();
   //(void)MetaVerbOf<Verbs::LowerOrEqual>();
   (void)MetaVerbOf<Verbs::Greater>();
   (void)MetaVerbOf<Verbs::Multiply>();
   //(void)MetaVerbOf<Verbs::GreaterOrEqual>();

   // Parse                                                             
   Many output;
   const auto parsed = UnknownParser::Parse(*this, output, 0, optimize);
   if (parsed != GetCount()) {
      Logger::Warning("Some characters were left out at the end, while parsing code:");
      Logger::Warning('{', Logger::Green, LeftOf (parsed), 
                           Logger::Red,   RightOf(parsed), '}');
   }
   return output;
}

/// Compare two tokens, ignoring case                                         
///   @param lhs the left token                                               
///   @param rhs the right token                                              
///   @return true if both loosely match                                      
constexpr bool CompareTokens(Token const& lhs, Token const& rhs) noexcept {
   return (lhs.size() == rhs.size() and (
      lhs.size() == 0 or ::std::equal(lhs.begin(), lhs.end(), rhs.begin(),
         [](const char& c1, const char& c2) noexcept {
            return c1 == c2 or (::std::toupper(c1) == ::std::toupper(c2));
         })
      ));
}

/// Compare two operators, ignoring case and spacing                          
///   @param lhs the left operator                                            
///   @param rhs the right operator                                           
///   @return true if both loosely match                                      
constexpr bool CompareOperators(Token const& lhs, Token const& rhs) noexcept {
   return CompareTokens(RTTI::IsolateOperator(lhs), RTTI::IsolateOperator(rhs));
}

/// Check if a string is reserved as a keyword/operator                       
///   @param text the text to check                                           
///   @return true if text is reserved                                        
bool Code::IsReserved(Text const& text) {
   for (int i = 0; i < static_cast<int>(Serial::Operator::Last); ++i) {
      if (CompareOperators(text, GetOperatorToken(static_cast<Serial::Operator>(i))))
         return true;
   }

   #if LANGULUS_FEATURE(MANAGED_REFLECTION)
      if (not RTTI::Registry::GetAmbiguousMeta(text).empty())
         return true;
   #endif

   return false;
}

/// A keyword must be made of only letters and numbers, namespace operator    
/// and/or underscores                                                        
///   @param text the text to check                                           
///   @return true if text is a valid Code keyword                            
/*bool IsKeywordSymbol(char a) {
   return IsNumerical(a) or IsAlphabetical(a) or a == ':';
}*/

/// A keyword must be made of only letters and numbers, namespace operator    
/// and/or underscores                                                        
///   @param text the text to check                                           
///   @return true if text is a valid Code keyword                            
bool Code::IsValidKeyword(Text const& text) {
   return IsKeyword(text);
}

/// Parse any code expression, anticipate anything                            
///   @param input the code to parse                                          
///   @param lhs [in/out] parsed content goes here (lhs)                      
///   @param precedence the last parsed operation precedence                  
///   @param optimize whether to attempt executing at compile-time            
///   @return number of parsed characters from input                          
size_t UnknownParser::Parse(Code const& input, Many& lhs, Real precedence, bool optimize) {
   Many rhs;
   size_t progress = 0;
   LglsVerboseFlowScoped("Parsing unknown");
   if (lhs.IsValid())
      LglsVerbose(Flow, "LHS: ", lhs);

   while (progress < input.GetCount()) {
      // Scan input until end                                           
      Code relevant = input.RightOf(progress);
      size_t localProgress = 0;
      Serial::Operator op;

      if (relevant[0] == '\0')
         break;
      else if (SkippedParser::Peek(relevant))
         localProgress = SkippedParser::Parse(relevant);
      else if ((op = OperatorParser::Peek(relevant)) != Serial::Operator::Noop)
         localProgress = OperatorParser::Parse(op, relevant, rhs, precedence, optimize);
      else if (KeywordParser::Peek(relevant))
         localProgress = KeywordParser::Parse(relevant, rhs);
      else if (NumberParser::Peek(relevant))
         localProgress = NumberParser::Parse(relevant, rhs);
      else
         LglsFlowError("Unexpected symbol");

      if (0 == localProgress) {
         // This occurs often, when a lower priority operator is        
         // waiting for higher priority stuff to be parsed first        
         break;
      }

      progress += localProgress;
   }

   // Input was parsed, relay content to output                         
   LglsVerboseFlow(Logger::Green, "Unknown parsed: ", rhs);
   lhs.Compose(Abandon(rhs));
   return progress;
}

/// Peek inside input, and return true if first symbol is skippable           
///   @param input the code to peek into                                      
///   @return true if input is skippable                                      
bool SkippedParser::Peek(Code const& input) noexcept {
   return StartsWithSkippable(input);
}

/// Parse a skippable, no content produced                                    
///   @param input code that starts with a skippable character                
///   @return number of parsed characters                                     
size_t SkippedParser::Parse(Code const& input) {
   size_t progress = 0;
   while (progress < input.GetCount()) {
      const auto relevant = input.RightOf(progress);

      if (*relevant <= 32 or *relevant >= 127) {
         // Skip a single skippable character                           
         ++progress;
         continue;
      }
      else if (relevant.StartsWith(GetOperatorToken(Serial::Operator::OpenLineComment))) {
         // Skip an entire line comment                                 
         const auto end_marker = GetOperatorToken(Serial::Operator::CloseLineComment);
         while (progress < input.GetCount() /*- end_marker.size()*/
         and not input.RightOf(progress).StartsWith(end_marker))
            ++progress;
         continue;
      }
      else if (relevant.StartsWith(GetOperatorToken(Serial::Operator::OpenComment))) {
         // Skip a block comment (across multiple new lines)            
         while (progress + 1 < input.GetCount() and (input[progress] != '*' or input[progress + 1] != '/'))
            ++progress;

         if (progress + 1 < input.GetCount())
            // Skip the "*/" tag                                        
            progress += 2;
         else 
            // Skip to end of input, "*/" was never found               
            progress = input.GetCount();

         continue;
      }

      // If reached, then something valuable was encountered            
      break;
   }

   LglsVerboseFlow("Skipped ", progress, " characters");
   return progress;
}

/// Peek inside input, and return true if first symbol is a character         
///   @param input the code to peek into                                      
///   @return true if input is a character                                    
bool KeywordParser::Peek(Code const& input) noexcept {
   return StartsWithLetter(input);
}

/// Gather all symbols of a keyword                                           
///   @param input the code to peek into                                      
///   @return the isolated keyword token                                      
Token KeywordParser::Isolate(Code const& input) noexcept {
   size_t progress = 0;
   while (progress < input.GetCount()) {
      const auto c = input[progress];
      if (not IsAlphabetical(c) and not IsNumerical(c))
         break;
      ++progress;
   }

   if (0 == progress)
      return {};

   return input.LeftOf(progress);
}

/// Parse keyword for a constant, data, or tag                                
/// Verbs are considered operators, not keywords                              
///   @param input the code to parse                                          
///   @param lhs [in/out] parsed content goes here (lhs)                      
///   @param allowCharge whether to parse charge (internal use)               
///   @return number of parsed characters                                     
size_t KeywordParser::Parse(Code const& input, Many& lhs, bool allowCharge) {
   // Isolate the keyword                                               
   size_t progress = 0;
   Token keyword = Isolate(input);
   if (keyword.empty())
      LglsFlowError("No keyword parsed (shouldn't be reachable)");

   progress += keyword.size();

   {
      auto relevant = input.RightOf(progress);
      while (OperatorParser::Peek(relevant) == Serial::Operator::Namespace) {
         // Namespace encountered immediately after the keyword, so     
         // concatenate them as many times as needed!                   
         LglsVerboseFlow("Namespace encountered, coalescing keywords...");
         const size_t namespace_operator_size = GetOperatorToken(Serial::Operator::Namespace).size();
         progress += namespace_operator_size;
         relevant = input.RightOf(progress);
         const Token next_keyword = Isolate(relevant);
         keyword = Token {
            keyword.data(),
            keyword.size() + namespace_operator_size + next_keyword.size()
         };
         progress += next_keyword.size();
         relevant = input.RightOf(progress);
      }
   }

   LglsVerboseFlowScoped("Keyword isolated: `", keyword, '`');

#if LANGULUS_FEATURE(MANAGED_REFLECTION)
   // If this is reached, then exactly one match in symbols.            
   // Push found meta data, if any.                                     
   const auto meta = Disambiguate(progress, input, keyword);
   if (not meta)
      LglsFlowError("Disambiguation of `", keyword, "` failed");

   const RTTI::DMeta dmeta = meta;
   const RTTI::TMeta tmeta = meta;
   const RTTI::CMeta cmeta = meta;

   if (dmeta) {
      LglsVerboseFlow("Keyword recognized as data type");
      if (allowCharge) {
         const auto relevant = input.RightOf(progress);
         if (ChargeParser::Peek(relevant) != Serial::Operator::Noop) {
            // Parse charge for the keyword                             
            Charge charge;
            progress += ChargeParser::Parse(relevant, charge);
            lhs << Recipe {dmeta, Many {}, charge};
            LglsVerboseFlow("Keyword memoized as Recipe");
         }
         else lhs << dmeta;
      }
      else lhs << dmeta;
   }

   if (tmeta) {
      LglsVerboseFlow("Keyword recognized as tag");
      lhs << tmeta;
   }

   if (cmeta) {
      LglsVerboseFlow("Keyword recognized as constant");
      lhs.Compose(Any::FromConstant(cmeta));
   }

   LglsVerboseFlow("Keyword parsed: `", keyword, "` as ", lhs, " (of type ", lhs.GetName(), ")");
   return progress;
#else
   (void)lhs;
   (void)allowCharge;
   LglsFlowError("Can't parse keyword, managed reflection feature is disabled");
#endif
}

#if LANGULUS_FEATURE(MANAGED_REFLECTION)
   /// Disambiguate a keyword                                                 
   ///   @param progress current position in input                            
   ///   @param input the input code (used only for debugging)                
   ///   @param keyword the keyword we'll be disambiguating                   
   ///   @return the disambiguated definition                                 
   auto KeywordParser::Disambiguate(
      size_t const progress, Code const& input, Token const& keyword
   ) -> RTTI::Inner::Definition const* {
      try { return RTTI::Registry::DisambiguateMeta(keyword); }
      catch (...) { LglsFlowError("Unknown keyword: `", keyword, '`'); }
      return nullptr;
   }
#endif

/// Peek inside input, and return true if first symbol is a digit, or a       
/// minus followed by a digit                                                 
///   @param input the code to peek into                                      
///   @return true if input begins with a number                              
bool NumberParser::Peek(Code const& input) noexcept {
   return StartsWithDigit(input);
}

/// Parse an integer or real number                                           
///   @param input the code to parse                                          
///   @param lhs [in/out] parsed content goes here (lhs)                      
///   @return number of parsed characters                                     
size_t NumberParser::Parse(Code const& input, Many& lhs) {
   Real rhs = 0;
   size_t progress = 0;
   LglsVerboseFlowScoped("Parsing number");

#if LANGULUS_COMPILER(WASM)
   // Some standard library implementations don't allow for             
   // `from_chars` that involve parsing float/double                    //TODO check if still true
   if constexpr (CT::Float<Real>)
      rhs = ::std::stof(std::string(Token(input.GetRaw(), input.GetRaw() + input.GetCount())));
   else if constexpr (CT::Double<Real>)
      rhs = ::std::stod(std::string(Token(input.GetRaw(), input.GetRaw() + input.GetCount())));
   
   static_assert(CT::Float<Real> or CT::Double<Real>, "Unsupported real number type");
#else
   if (auto [p, ec] = ::std::from_chars(input.GetRaw(), input.GetRaw() + input.GetCount(), rhs);
      ec == ::std::errc()) {
      progress = p - input.GetRaw();
   }
#endif

   LglsVerboseFlow(Logger::Green, "Number parsed: ", rhs);
   lhs << rhs;
   return progress;
}

/// Peek inside input, and return true if it begins with one of the           
/// built-in operators                                                        
///   @param input the code to peek into                                      
///   @return true if input begins with an operators                          
auto OperatorParser::PeekBuiltin(Code const& input) noexcept -> Serial::Operator {
   for (int i = int(Serial::Operator::OpenScope); i < int(Serial::Operator::Last); ++i) {
      if (i != int(Serial::Operator::Mass) and i != int(Serial::Operator::Rate)
      and i != int(Serial::Operator::Time) and i != int(Serial::Operator::Precedence)
      and StartsWithOperator(input, Serial::Operator(i)))
         return Serial::Operator(i);
   }

   return Serial::Operator::Noop;
}

/// Peek inside input, and return true if it begins with one of the           
/// builtin or reflected operators                                            
///   @param input the code to peek into                                      
///   @return true if input begins with an operators                          
auto OperatorParser::Peek(Code const& input) noexcept -> Serial::Operator {
   if (not input)
      return Serial::Operator::Noop;

   const auto builtin = PeekBuiltin(input);
   if (builtin != Serial::Operator::Noop) {
      // Some built-in operators are handled as verbs                   
      switch(builtin) {
         case Serial::Operator::And:
         case Serial::Operator::Or:
            return Serial::Operator::CustomOp;
         default:
            return builtin;
      }
   }

   #if LANGULUS_FEATURE(MANAGED_REFLECTION)
      auto word = Isolate(input);
      do {
         auto found = RTTI::Registry::GetMetaVerbByToken(word);
         if (found)
            return Serial::Operator::CustomOp;
         word = word.substr(0, word.size() - 1);
      }
      while(not word.empty() and IsOperator(*word.rbegin()));
   #endif

   return Serial::Operator::Noop;
}

/// Isolate an operator                                                       
///   @param input the code to parse                                          
///   @return the isolated operator                                           
Token OperatorParser::Isolate(Code const& input) noexcept {
   // These can be either a word separated by operators/spaces, or      
   // operators separated by spaces/numbers/characters                  
   if (StartsWithLetter(input))
      return KeywordParser::Isolate(input);

   // Isolate an operator separated by spaces/letters/digits, or        
   // built-in operators, such as '(', '"', etc.                        
   size_t progress = 0;
   while (progress < input.GetCount()) {
      const auto relevant = input.RightOf(progress);
      if (KeywordParser::Peek(relevant)
      or NumberParser::Peek(relevant)
      or SkippedParser::Peek(relevant)
      /*or PeekBuiltin(relevant) != Serial::Operator::Noop*/)
         break;
      ++progress;
   }

   if (0 == progress)
      return {};

   return input.LeftOf(progress);
}

/// Parse op-expression, operate on current output (lhs) and content (rhs)    
///   @attention skippable expressions are not handled here!                  
///   @attention charge-expressions are not handled here!                     
///   @param op the built-in operator if any, or CustomOp                     
///   @param input the code to parse                                          
///   @param lhs [in/out] the operator expression will go here                
///   @param priority the priority of the last parsed element                 
///   @param optimize the priority of the last parsed element                 
///   @return number of parsed characters                                     
size_t OperatorParser::Parse(
   Serial::Operator op, Code const& input, Many& lhs, Real priority, bool optimize
) {
   LglsAssumeDev(op != Serial::Operator::Noop);
   size_t progress = 0;
   if (op != Serial::Operator::CustomOp) {
      // Skip the operator, we already know it                          
      const auto token = GetOperatorToken(op);
      progress += token.size();
      LglsVerboseFlowScoped("Parsing built-in operator: ", RTTI::IsolateOperator(token));
      const Code relevant = input.RightOf(progress);

      // Handle built-in operators first                                
      switch (op) {
      case Serial::Operator::OpenScope:
      case Serial::Operator::OpenScopeAlt:
         return progress + ParseContent(op, relevant, lhs, optimize);
      case Serial::Operator::CloseScope:
      case Serial::Operator::CloseScopeAlt:
         return 0;
      case Serial::Operator::OpenString:
      case Serial::Operator::OpenStringAlt:
      case Serial::Operator::OpenCode:
      case Serial::Operator::OpenCharacter:
         return progress + ParseString(op, relevant, lhs);
      case Serial::Operator::OpenByte:
         return progress + ParseBytes(relevant, lhs);
      case Serial::Operator::Past:
      case Serial::Operator::Future:
         return progress + ParsePhase(op, lhs);
      case Serial::Operator::Null:
         return progress + 4;
      case Serial::Operator::SelectThing:
      case Serial::Operator::SelectIdea:
         return progress + ParseKeyword(op, relevant, lhs);
      default:
         LglsFlowError("Unhandled built-in operator");
      }
   }
   else {
      #if LANGULUS_FEATURE(MANAGED_REFLECTION)
         RTTI::VMeta found;
         auto word = Isolate(input);
         do {
            found = RTTI::Registry::GetMetaVerbByToken(word);
            if (found)
               break;
            word = word.substr(0, word.size() - 1);
         }
         while(not word.empty() and IsOperator(*word.rbegin()));

         // Handle a reflected verb                                     
         if (found.GetPrecedence() and priority >= found.GetPrecedence()) {
            LglsVerboseFlow(Logger::Yellow, "Delaying reflected operator `", found, 
                                             "` due to a prioritized operation");
            return 0;
         }

         progress += word.size();
         LglsVerboseFlowScoped("Parsing reflected verb: `", word, "` (a.k.a. ", found, ")");
         auto operation = Verb::From(found);
         if ((CompareOperators(word, found.GetNegativeName()) and not CompareOperators(word, found.GetPositiveName()))
         or  (CompareOperators(word, found.GetNegativeOperator()) and not CompareOperators(word, found.GetPositiveOperator())))
            operation.SetMass(-1);

         const Code relevant = input.RightOf(progress);
         return progress + ParseReflected(operation, relevant, lhs, optimize);
      #else
         LglsFlowError("Can't parse reflected verb, managed reflection feature is disabled");
      #endif
   }
   return 0;
}

/// Parse a content scope                                                     
///   @param op the content opening operator (used for ranges)                
///   @param input the code to parse                                          
///   @param lhs [in/out] parsed content goes here (lhs)                      
///   @param optimize attempt compile-time execution                          
///   @return number of parsed characters                                     
size_t OperatorParser::ParseContent(
   Serial::Operator, Code const& input, Many& lhs, bool optimize
) {
   size_t progress = 0;

   // Can define contents for one element at a time                     
   if (lhs.GetCount() > 1)
      LglsFlowError("Content scope for multiple elements is not allowed: ", lhs);

   // We don't know what to expect, so we attempt blind parse           
   Many rhs;
   progress = UnknownParser::Parse(input, rhs, 0, optimize);

   // Account for the closing content scope                             
   const auto remaining = input.RightOf(progress);
   if (StartsWithOperator(remaining, Serial::Operator::CloseScope))
      progress += Serial::CloseScope.Token.size();
   else if (StartsWithOperator(remaining, Serial::Operator::CloseScopeAlt))
      progress += Serial::CloseScopeAlt.Token.size();
   else
      LglsFlowError("Missing closing bracket");

   // Insert to new content in rhs to the already available lhs         
   InsertContent(rhs, lhs);

   //TODO open/closed ranges depending on op, push markers to lhs depending on op and endop
   return progress;
}

static bool NeedsRuntimeConstruction(Many const& operand) {
   if (operand.IsMissing() or operand.Is<Verb>())
      return true;

   bool deferred = false;
   const auto check = [&](Many const& child) {
      deferred = NeedsRuntimeConstruction(child);
      return not deferred;
   };
   if (operand.IsDeep())
      operand.ForEach([&](Many const& child) { return check(child); });
   else
      operand.ForEach(
         [&](Tag const& tag) { return check(tag.GetData()); },
         [&](Recipe const& recipe) { return check(recipe.GetDescriptor()); }
      );
   return deferred;
}

/// Insert content to lhs, instantiating it if we have to                     
/// Content is always inserted to the last element in LHS, if multiple        
/// elements are present. If last element is a meta definition, the           
/// definition will be replaced by the instantiated element                   
///   @param rhs the content to insert                                        
///   @param lhs the place where the content will be inserted                 
void OperatorParser::InsertContent(Many& rhs, Many& lhs) {
   if (not lhs) {
      // If output is untyped, we directly push content, regardless     
      // if it's filled with something or not - a scope is a scope.     
      // If empty, it will just merge states.                           
      // A phase followed by a scope marks the scope's content as its filter.
      if (not rhs.IsMissing()) {
         if (lhs.IsPast())
            rhs.EnablePast();
         if (lhs.IsFuture())
            rhs.EnableFuture();
      }
      lhs.Compose(Move(rhs));
      LglsVerbose(Flow, "Untyped content: ", Logger::Cyan, lhs);
   }
   else if (lhs.Is<DMeta>()) {
      // The content is for an uninstantiated data scope                
      const auto meta = lhs.AsAt<DMeta>(Index::Last);
      LglsAssert(meta, "Bad data id");

      if (meta.Is(MetaDataOf<Verb>())) {
         // We are instantiating an undecided verb                      
         lhs.EraseAt(Index::Last);
         lhs.Compose(Verb {Absorb, Move(rhs)});
         LglsVerbose(Flow, "Instantiated verb: ", Logger::Cyan, lhs);
      }
      else if (meta.Is(MetaDataOf<Tag>())) {
         // We are instantiating an undecided tag                       
         lhs.EraseAt(Index::Last);
         lhs.Compose(Tag {Absorb, Move(rhs)});
         LglsVerbose(Flow, "Instantiated tag: ", Logger::Cyan, lhs);
      }
      else if (not meta.GetProducer()) {
         if (NeedsRuntimeConstruction(rhs)) {
            lhs.EraseAt(Index::Last);
            lhs.Compose(Verbs::Create {}.In(Recipe::Of(meta, Absorb, Move(rhs))));
            return;
         }

         Any constExpr;
         constExpr.SetType(meta);

         if (not rhs and meta.GetDefaultConstructor()) {
            // Invoke default-construction                              
            constExpr.Emplace();
            lhs.EraseAt(Index::Last);
            lhs.Compose(Abandon(constExpr));
            LglsVerbose(Flow, "Instantiated default-constructed constexpr item: ", Logger::Cyan, lhs);
         }
         else {
            // Invoke the descriptor-constructor only if we have to     
            LglsAssert(meta.GetDescribeConstructor(), "Item no describe-constructible");
            constExpr.Emplace(Describe {Neat {Move {rhs}}});
            lhs.EraseAt(Index::Last);
            lhs.Compose(Abandon(constExpr));
            LglsVerbose(Flow, "Instantiated describe-constructed constexpr item: ", Logger::Cyan, lhs);
         }
      }
      else {
         // Producer available, creation is context dependent.          
         // Instantiate a recipe for later.                             
         lhs.EraseAt(Index::Last);
         lhs.Compose(Recipe::Of(meta, Absorb, Move(rhs)));
         LglsVerbose(Flow, "Instantiated recipe: ", Logger::Cyan, lhs);
      }
   }
   else if (lhs.Is<VMeta>()) {
      // The content is for an uninstantiated verb scope                
      const auto meta = lhs.AsAt<VMeta>(Index::Last);
      LglsAssert((bool) meta, "Bad verb id");

      auto verb = Verb::From(meta, Move(rhs));
      lhs.EraseAt(Index::Last);
      lhs.Compose(Abandon(verb));
      LglsVerbose(Flow, "Constructed from VMeta: ", Logger::Cyan, lhs);
   }
   else if (lhs.Is<TMeta>()) {
      // The content is for an uninstantiated tag scope               
      const auto meta = lhs.AsAt<TMeta>(Index::Last);
      LglsAssert((bool) meta, "Bad tag id");

      auto tag = Tag::From(meta, Absorb, Move(rhs));
      lhs.EraseAt(Index::Last);
      lhs.Compose(Abandon(tag));
      LglsVerbose(Flow, "Constructed from TMeta: ", Logger::Cyan, lhs);
   }
   else if (lhs.Is<Verb>()) {
      // The content is for an instantiated verb scope                  
      auto& verb = lhs.AsAt<Verb>(Index::Last);
      verb.Compose(Move(rhs));
      LglsVerbose(Flow, "Constructed from Verb ", Logger::Cyan, lhs);
   }
   else if (lhs.Is<Recipe>()) {
      // The content is for an instantiated data scope                  
      auto& recipe = lhs.AsAt<Recipe>(Index::Last);
      recipe << Move(rhs);
      LglsVerbose(Flow, "Constructed from Recipe ", Logger::Cyan, lhs);
   }
   else {
      Logger::Error("Bad scope for ", lhs, " (", lhs.GetName(), ')');
      Logger::Error("Content to insert is: ", rhs, " (", rhs.GetName(), ')');
      throw Exception("Syntax error - bad scope");
   }
}

/// String/character/code scope                                               
///   @param op the starting operator                                         
///   @param input the code to parse                                          
///   @param lhs [in/out] parsed content goes here (lhs)                      
///   @return number of parsed characters                                     
size_t OperatorParser::ParseString(
   const Serial::Operator op, Code const& input, Many& lhs
) {
   size_t progress = 0;
   size_t depth = 1;
   while (progress < input.GetCount()) {
      // Collect all characters in scope, essentially gobbling them     
      // up into a text container until matching token is reached       
      const auto relevant = input.RightOf(progress);

      switch (op) {
      case Serial::Operator::OpenString:
      case Serial::Operator::OpenStringAlt: {
         // Finish up a "string" or `string`                            
         //TODO handle escapes!
         const auto closer = op == Serial::Operator::OpenString
                                 ? Serial::Operator::CloseString
                                 : Serial::Operator::CloseStringAlt;

         if (StartsWithOperator(relevant, closer)) {
            size_t const tokenSize = GetOperatorToken(closer).size();
            lhs << Text {Clone(input.LeftOf(progress))};
            LglsVerboseFlow("String parsed: ", lhs);
            return tokenSize + progress;
         }
         break;
      }
      case Serial::Operator::OpenCharacter: {
         // Finish up a 'c'haracter                                     
         //TODO handle escapes!
         if (StartsWithOperator(relevant, Serial::Operator::CloseCharacter)) {
            size_t const tokenSize = Serial::CloseCharacter.Token.size();
            lhs << input[0];
            LglsVerboseFlow("Character parsed: ", lhs);
            return tokenSize + progress;
         }
         break;
      }
      case Serial::Operator::OpenCode: {
         // Finish up a {code}                                          
         // Nested code scopes are handled gracefully                   
         if (StartsWithOperator(relevant, Serial::Operator::OpenCode))
            ++depth;
         else if (StartsWithOperator(relevant, Serial::Operator::CloseCode)) {
            --depth;

            if (0 == depth) {
               size_t const tokenSize = Serial::CloseCode.Token.size();
               lhs << Clone(input.LeftOf(progress));
               LglsVerboseFlow("Code parsed: ", lhs);
               return tokenSize + progress;
            }
         }
         break;
      }
      default: LglsFlowError("Unexpected string operator");
      }

      ++progress;
   }

   LglsFlowError("Unexpected EOF when parsing string/character/code");
   return progress;
}

/// Byte scope parser                                                         
///   @param input the code to parse                                          
///   @param lhs [in/out] here goes the byte sequence                         
///   @return number of parsed characters                                     
size_t OperatorParser::ParseBytes(Code const& input, Many& lhs) {
   size_t progress = 0;
   while (progress < input.GetCount()) {
      const auto c = input[progress];
      if (IsNumerical(c)) {
         ++progress;
         continue;
      }

      const char lc = ToLowercase(c);
      if (lc >= 'a' and lc <= 'f') {
         ++progress;
         continue;
      }

      break;
   }

   // Parse all bytes                                                   
   Bytes result;
   auto i = input.GetRaw();
   const auto iEnd = i + progress;
   uint8_t stager = 0;
   uint8_t shifter = 4;
   while (i != iEnd) {
      stager |= uint8_t(*i - (IsNumerical(*i) ? '0' : 'a')) << shifter;

      if (shifter == 0) {
         result << Byte {stager};
         stager = 0;
         shifter = 4;
      }
      else shifter = 0;

      ++i;
   }

   // There might be a leftover byte                                    
   if (shifter == 0)
      result << Byte {stager};

   lhs << Abandon(result);
   return progress;
}

/// Phase contents                                                            
///   @param op the phase operator                                            
///   @param lhs [in/out] phased content goes here                            
///   @return number of parsed characters                                     
size_t OperatorParser::ParsePhase(const Serial::Operator op, Many& lhs) {
   if (op == Serial::Operator::Past)
      lhs.EnablePast();
   else
      lhs.EnableFuture();
   return 0;
}

/// Keyword parser (for after # or ## operators)                              
///   @param op the operator                                                  
///   @param input the code to parse                                          
///   @param lhs [in/out] selected idea goes here                             
///   @return number of parsed characters                                     
size_t OperatorParser::ParseKeyword(
   const Serial::Operator op, Code const& input, Many& lhs
) {
   size_t progress = 0;
   if (SkippedParser::Peek(input)) {
      LglsFlowError("Syntax error - # and ## should be followed "
                    "by either a keyword, or a scope");
   }

   // Try parsing a keyword                                             
   Many content;
   const auto keyword = KeywordParser::Isolate(input);
   if (keyword.empty()) {
      // Try parsing a scope?                                           
      const auto next_op = OperatorParser::Peek(input);
      switch (next_op) {
      case Serial::Operator::OpenScope:     case Serial::Operator::OpenScopeAlt:
      case Serial::Operator::OpenString:    case Serial::Operator::OpenStringAlt:
      case Serial::Operator::OpenCharacter: case Serial::Operator::OpenCode:
         break;
      default:
         LglsFlowError("Syntax error - # and ## should be followed by "
                       "either a keyword, or a scope");
      }

      // Scoped data was found                                          
      progress += OperatorParser::Parse(next_op, input, content, 0, true);
   }
   else {
      // If reached, then a keyword was found                           
      progress += keyword.size();
      content << Text {Clone(keyword)};
   }

   // LOCAL (not upstream): a single Many argument is an "ambiguous        
   // construction" for Recipe - absorb the content explicitly             
   if (op == Serial::Operator::SelectIdea) {
      // Implicitly create/select an idea from a Thing inside context   
      auto verb = Verbs::Select(Recipe::Of("Idea", Langulus::Absorb, Abandon(content)))
                            .In(Many::Past("Thing"));

      // Check if there's a scope after an idea - it can be used to     
      // assemble the idea into data, while optionally providing        
      // future arguments for that process                              
      const auto tail = input.RightOf(progress);
      const auto next_op = OperatorParser::Peek(tail);
      if (next_op == Serial::Operator::OpenScope
      or  next_op == Serial::Operator::OpenScopeAlt) {
         // Scoped data was found                                       
         // Wrap everything in a Verbs::Do                              
         Many arguments;
         progress += OperatorParser::Parse(next_op, tail, arguments, 0, true);
         lhs.Compose(Verbs::Do{Abandon(arguments)}.In(Abandon(verb)));
      }
      else lhs.Compose(Abandon(verb));
   }
   else if (op == Serial::Operator::SelectThing) {
      // Implicitly select an object by name from Thing in the context  
      // The ambient Thing is supplied by the executor. A typed past placeholder
      // instead requires a separate temporal producer, even in an immediate query.
      lhs.Compose(Verbs::Select{Recipe::Of("Thing", Langulus::Absorb, Abandon(content))});
   }
   else LglsFlowError("Not a supported keyword operator: ", GetOperatorToken(op));

   return progress;
}

static bool IsCompileTimeOperand(Many const& operand, bool allowMissing = false) {
   if (!operand.IsValid())
      return true;
   if ((!allowMissing && operand.IsMissing()) || operand.IsSparse())
      return false;

   bool ready = true;
   const auto check = [&](Many const& child) {
      return ready = IsCompileTimeOperand(child, allowMissing);
   };
   if (operand.IsDeep())
      operand.ForEach([&](Many const& child) { return check(child); });
   else operand.ForEach(
      [&](Verb const& verb) {
         if (verb.IsDone())
            return ready = verb.GetOutput().IsValid() && check(verb.GetOutput());
         return ready = !verb.GetCharge().IsFlowDependent()
                     && check(verb.GetLHS()) && check(verb.GetRHS());
      },
      [&](Tag const& tag) { return check(tag.GetData()); },
      [&](Recipe const& recipe) { return check(recipe.GetDescriptor()); }
   );
   return ready;
}

/// Execute a reflected verb operator                                         
///   @param op the operator to execute                                       
///   @param input the code to parse                                          
///   @param lhs [in/out] result of the operator goes here                    
///   @param optimize whether or not to attempt executing at compile-time     
///   @return number of parsed characters                                     
size_t OperatorParser::ParseReflected(
   Verb& op, Code const& input, Many& lhs, bool optimize
) {
   size_t progress = 0;
   Code relevant = input;

   // Parse charge if any                                               
   if (ChargeParser::Peek(relevant) != Serial::Operator::Noop) {
      progress += ChargeParser::Parse(relevant, op.GetCharge());
      relevant = input.RightOf(progress);
   }
   
   // Parse RHS for the operator                                        
   Many parsed_arguments;
   progress += UnknownParser::Parse(
      relevant, parsed_arguments, op.GetVerb().GetPrecedence(), optimize
   );

   // Grouping doesn't evaluate its operands. Keep unresolved branches intact
   // and reuse the parser's owned left operand when extending a list.
   if (optimize and op.IsVerb<Verbs::Conjunct>() and not op.GetCharge().IsFlowDependent()) {
      const bool disjunct = op.GetMass() < 0;
      const auto defaultMass = disjunct ? -Charge::DefaultMass : Charge::DefaultMass;
      // Do not discard an explicit mass before nested flow charges are resolved.
      if (op.GetMass() == defaultMass
      or (IsCompileTimeOperand(lhs, true) and IsCompileTimeOperand(parsed_arguments, true))) {
         Flow::Inner::JoinConjunctOperands(lhs, parsed_arguments, disjunct);
         return progress;
      }
   }

   // Populate the verb with the collected context & arguments          
   op.In(Move(lhs));
   op.SetArgument(Abandon(parsed_arguments));

   if (optimize and not op.GetCharge().IsFlowDependent()
   and IsCompileTimeOperand(op.GetLHS())
   and IsCompileTimeOperand(op.GetRHS())) {
      // Try executing operator at compile-time                         
      LglsVerboseFlowScoped("Attempting compile-time execution of {", op,
         "} (a.k.a. ", op.GetVerb().GetPositiveName(), ")");

      // Next-execute the argument first                                
      /*bool unusedSkipper = false;
      Many unusedContext;
      Many argument;
      const Many flow = op.GetRHS();
      if (Flow::Execute(flow, unusedContext, argument, true, unusedSkipper, true)) {
         // Then the verb itself                                        
         Many opSrcBackup = Move(op.GetLHS());
         //Many opArgBackup = Move(op.GetRHS());

         if (op.SetArgument(argument).In(lhs).Run()) {
            // The verb was executed at compile-time, so directly       
            // substitute LHS with the verb's output                    
            LglsVerboseFlow("Verb was executed at compile time: ", op.GetOutput());
            lhs = Move(op.GetOutput());
            return progress;
         }
         else {
            op.In(Abandon(opSrcBackup));
            //op.SetArgument(Abandon(opArgBackup));
            IF_SAFE(op.GetOutput().Reset());
         }
      }
      else {*/
               // Argument didn't execute, but we could still try to          
               // pre-compute the op. Like for example when conjuncting       
               // two containers.                                             
         //Many opSrcBackup = Move(op.GetLHS());
         try {
            // Integration marks nested verbs done, even if this speculative
            // compile-time execution later fails.
            auto integrated = Verb {Clone(op)};
            if (Flow::IntegrateVerb({}, integrated, true) and integrated.Run()) {
               // The verb was executed at compile-time, so directly       
               // substitute LHS with the verb's output                    
               lhs = Move(integrated.GetOutput());
               LglsVerboseFlow(Logger::DarkGreen, "Verb was executed at compile-time, resulting in {", lhs, '}');
               return progress;
            }
            else LglsVerbose(Warning, "Verb couldn't be run at compile-time (no satisfaction), and will propagate as: ", op);

         } catch(...) {
            LglsVerbose(Error, "Verb can't be run at compile-time (exception), and will propagate as: ", op);
         }
         /*else {
            op.In(Abandon(opSrcBackup));
            IF_SAFE(op.GetOutput().Reset());
         }*/
      //}
   }

   // Either compile-time execution is impossible, or we don't          
   // want it, so directly substitute LHS with the verb                 
   lhs = Move(op);
   return progress;
}

/// Peek inside input, and return true if it begins with one of the           
/// built-in operators for charging                                           
///   @param input the code to peek into                                      
///   @return true if input begins with an operator for charging              
auto ChargeParser::Peek(Code const& input) noexcept -> Serial::Operator {
   // Parse skippables if any                                           
   auto relevant = input;
   if (SkippedParser::Peek(relevant)) {
      const auto offset = SkippedParser::Parse(relevant);
      relevant = input.RightOf(offset);
   }

   // Find the charge operator                                          
   for (int i = 0; i < int(Serial::Operator::Last); ++i) {
      if ((i == int(Serial::Operator::Mass) or i == int(Serial::Operator::Rate)
        or i == int(Serial::Operator::Time) or i == int(Serial::Operator::Precedence))
      and StartsWithOperator(relevant, Serial::Operator(i)))
         return Serial::Operator(i);
   }

   return Serial::Operator::Noop;
}

/// Parse mass/time/frequency/priority operators                              
///   @param input the code to parse                                          
///   @param charge [out] parsed charge goes here                             
///   @return number of parsed characters                                     
size_t ChargeParser::Parse(Code const& input, Charge& charge) {
   size_t progress = 0;
   LglsVerboseFlowScoped("Parsing charge");

   while (progress < input.GetCount()) {
      // Scan input until end of charge operators/code                  
      auto relevant = input.RightOf(progress);
      if (not relevant or relevant[0] == '\0')
         break;

      // Parse skippables if any                                        
      if (SkippedParser::Peek(relevant)) {
         progress += SkippedParser::Parse(relevant);
         relevant = input.RightOf(progress);
      }

      // Find the charge operator                                       
      auto op = ChargeParser::Peek(relevant);
      if (op == Serial::Operator::Noop)
         return progress;

      const auto token = GetOperatorToken(op);
      progress += token.size();
      relevant = input.RightOf(progress);
      LglsVerboseFlow("Parsing charge operator: ", token);

      // Skip any spacing and consume '-' operators here                
      bool reverse = false;
      while (SkippedParser::Peek(relevant) or relevant[0] == '-') {
         progress += SkippedParser::Parse(relevant);
         relevant = input.RightOf(progress);
         if (relevant[0] == '-') {
            ++progress;
            reverse = not reverse;
            relevant = input.RightOf(progress);
         }
      }

      // For each charge operator encountered - parse a RHS             
      Many rhs;
      if (KeywordParser::Peek(relevant)) {
         // Charge parameter can be a keyword, like a constant,         
         // but is not allowed to have charge on its own, to            
         // avoid endless nesting - you must wrap it in a scope         
         progress += KeywordParser::Parse(relevant, rhs, false);
      }
      else if (NumberParser::Peek(relevant)) {
         // Can be a literal number                                     
         progress += NumberParser::Parse(relevant, rhs);
      }
      else if (OperatorParser::Peek(relevant) == Serial::Operator::OpenScope) {
         // Can be anything wrapped in a scope                          
         progress += OperatorParser::Parse(Serial::Operator::OpenScope, relevant, rhs, 0, true);
      }
      else LglsError("Unexpected symbol");

      // Save changes                                                   
      // As<real> may throw here, if RHS did not convert to real - this 
      // is later caught and handled gracefully.                        
      auto asReal = rhs.As<Real>();
      if (reverse)
         asReal *= Real {-1};

      switch (op) {
      case Serial::Operator::Mass:
         charge.mass = asReal;
         break;
      case Serial::Operator::Rate:
         charge.rate = asReal;
         break;
      case Serial::Operator::Time:
         charge.time = asReal;
         break;
      case Serial::Operator::Precedence:
         charge.precedence = asReal;
         break;
      default:
         LglsError("Invalid charge operator: ", token);
      }
   }

   LglsVerboseFlow("Charge parsed: ", charge);
   return progress;
}