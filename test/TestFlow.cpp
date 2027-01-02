///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include "Common.hpp"
#include <Langulus/CAPI/Annies.h>
#include <Langulus/Testing/Dumping.hpp>
#include <Langulus/Temporal.hpp>
#include <Langulus/Verbs/Do.hpp>
#include <Langulus/Verbs/Associate.hpp>
#include <Langulus/Verbs/Create.hpp>
#include <Langulus/Verbs/Select.hpp>
#include <Langulus/Verbs/Catenate.hpp>
#include <Langulus/Verbs/Conjunct.hpp>
#include <Langulus/Verbs/Interpret.hpp>
#include <Langulus/Verbs/Multiply.hpp>
#include <limits>

#if LANGULUS_FEATURE(MANAGED_REFLECTION)
TEST_CASE("The parser folds C callback verbs when optimization is enabled") {
   static unsigned calls = 0;
   const LangulusRTTIVerbDescriptor descriptor {
      "capifold", nullptr, nullptr, 6,
      reinterpret_cast<const LangulusRTTIType*>(MetaDataOf<Real>().GetDefinition()),
      [](void* self, LangulusVerb* verb) {
         ++calls;
         const Many output {5};
         return *static_cast<Real const*>(self) == 3_real
            and LangulusVerbSetOutput(verb, reinterpret_cast<LangulusMany const*>(&output))
            and LangulusVerbDone(verb);
      }
   };
   REQUIRE(LangulusVerbRegister(&descriptor));
   const auto code = "3 capifold 4"_code;
   REQUIRE(code.Parse(false).Is<Verb>());
   CHECK(calls == 0);
   CHECK(code.Parse() == Many {5});
   CHECK(calls == 1);
}
#endif

TEST_CASE("Built-in numbers support multiplication and division") {
   REQUIRE("2 * 3"_code.Parse() == Many {6_real});
   REQUIRE("6 / 2"_code.Parse() == Many {3_real});

   const auto check = []<class T, class U>(T lhs, U rhs, T expected, bool divide = false) {
      Verbs::Multiply verb {rhs};
      verb.In(lhs);
      if (divide)
         verb.SetMass(-1);
      REQUIRE(Flow::ExecuteVerb({}, verb, true));
      REQUIRE(verb.GetOutput() == Many {expected});
      REQUIRE(verb.GetLHS() == Many {lhs});
   };
   check(::std::int8_t {6}, ::std::int16_t {2}, ::std::int8_t {12});
   check(::std::uint64_t {6}, ::std::int32_t {2}, ::std::uint64_t {3}, true);
   check(1.5, 2.0f, 3.0);
   check(7, 0.5, 0);

   Verbs::Multiply multiple {2, 3};
   multiple.In(4);
   REQUIRE(Flow::ExecuteVerb({}, multiple, true));
   REQUIRE(multiple.GetOutput() == Many {24});

   Verbs::Multiply zero {0};
   zero.In(6).SetMass(-1);
   REQUIRE_FALSE(Flow::ExecuteVerb({}, zero, true));
   Verbs::Multiply overflow {2};
   overflow.In(::std::numeric_limits<int>::max());
   REQUIRE_FALSE(Flow::ExecuteVerb({}, overflow, true));
   Verbs::Multiply divisionOverflow {-1};
   divisionOverflow.In(::std::numeric_limits<int>::min()).SetMass(-1);
   REQUIRE_FALSE(Flow::ExecuteVerb({}, divisionOverflow, true));
   Verbs::Multiply outOfRange {-1};
   outOfRange.In(1u);
   REQUIRE_FALSE(Flow::ExecuteVerb({}, outOfRange, true));

}

TEST_CASE("Do preserves tags while dispatching a flow") {
   Tag tagged = Tag::From(MetaTagOf<Tags::Name>(), 6_real);
   Verbs::Do dispatch {Piecewise, Verbs::Multiply {2_real}};
   REQUIRE(InvokeAbility(tagged, dispatch));
   REQUIRE(dispatch.GetOutput().Is<Tag>());
   const auto& output = dispatch.GetOutput().As<Tag>();
   REQUIRE(output.GetTag() == tagged.GetTag());
   REQUIRE(output.GetData() == Many {12_real});
}

TEST_CASE("Parsing verbs with missing operands") {
   CHECK("? conjunct 1"_code.Parse(false) == Many {Verbs::Conjunct {1_real}.In(Many::Past())});
   CHECK("?? conjunct 1"_code.Parse(false) == Many {Verbs::Conjunct {1_real}.In(Many::Future())});
   CHECK("1 conjunct ?"_code.Parse(false) == Many {Verbs::Conjunct {Absorb, Many::Past()}.In(1_real)});
   CHECK("1 conjunct ??"_code.Parse(false) == Many {Verbs::Conjunct {Absorb, Many::Future()}.In(1_real)});
   CHECK("? conjunct ??"_code.Parse(false) == Many {Verbs::Conjunct {Absorb, Many::Future()}.In(Many::Past())});
   CHECK("1 conjunct 2"_code.Parse() == Many {1_real, 2_real});
}

TEST_CASE("Conjunction preserves missing operands when optimized") {
   const auto checkPair = [](Many const& result, bool firstPast, bool secondPast, bool isOr) {
      REQUIRE(result.IsDeep());
      REQUIRE(result.GetCount() == 2);
      CHECK_FALSE(result.IsMissing());
      CHECK(result.IsOr() == isOr);
      CHECK(result.AsAt<Many>(0).IsPast() == firstPast);
      CHECK(result.AsAt<Many>(0).IsFuture() == !firstPast);
      CHECK(result.AsAt<Many>(1).IsPast() == secondPast);
      CHECK(result.AsAt<Many>(1).IsFuture() == !secondPast);
   };

   checkPair("?, ??"_code.Parse(), true, false, false);
   checkPair("? conjunct ?"_code.Parse(), true, true, false);
   checkPair("?? or ?"_code.Parse(), false, true, true);

   const auto leftMissing = "? conjunct 1"_code.Parse();
   REQUIRE(leftMissing.IsDeep());
   REQUIRE(leftMissing.GetCount() == 2);
   CHECK_FALSE(leftMissing.IsMissing());
   CHECK(leftMissing.AsAt<Many>(0).IsPast());
   CHECK(leftMissing.AsAt<Many>(1).As<Real>() == 1_real);

   const auto rightMissing = "1 conjunct ??"_code.Parse();
   REQUIRE(rightMissing.IsDeep());
   REQUIRE(rightMissing.GetCount() == 2);
   CHECK_FALSE(rightMissing.IsMissing());
   CHECK(rightMissing.AsAt<Many>(0).As<Real>() == 1_real);
   CHECK(rightMissing.AsAt<Many>(1).IsFuture());

   const auto chained = "?, ??, 1"_code.Parse();
   REQUIRE(chained.IsDeep());
   REQUIRE(chained.GetCount() == 3);
   CHECK_FALSE(chained.IsMissing());
   CHECK(chained.AsAt<Many>(0).IsPast());
   CHECK(chained.AsAt<Many>(1).IsFuture());
   CHECK(chained.AsAt<Many>(2).As<Real>() == 1_real);

   for (bool isOr : {false, true}) {
      const Code code = isOr ? Code {"? or ?? or ?"} : Code {"?, ??, ?"};
      const auto result = code.Parse();
      REQUIRE(result.IsDeep());
      REQUIRE(result.GetCount() == 3);
      CHECK_FALSE(result.IsMissing());
      CHECK(result.IsOr() == isOr);
      CHECK(result.AsAt<Many>(0).IsPast());
      CHECK(result.AsAt<Many>(1).IsFuture());
      CHECK(result.AsAt<Many>(2).IsPast());
   }

   const auto typed = "number?, number??"_code.Parse();
   checkPair(typed, true, false, false);
   CHECK(typed.AsAt<Many>(0).As<DMeta>() == MetaOf<AbstractNumber>());
   CHECK(typed.AsAt<Many>(1).As<DMeta>() == MetaOf<AbstractNumber>());

   const auto nested = "(? * 2), ??"_code.Parse();
   REQUIRE(nested.IsDeep());
   REQUIRE(nested.GetCount() == 2);
   REQUIRE(nested.AsAt<Many>(0).Is<Verb>());
   CHECK(nested.AsAt<Many>(0).As<Verb>().GetLHS().IsPast());
   CHECK(nested.AsAt<Many>(1).IsFuture());

   const auto mixed = "(1 or 2), ?"_code.Parse();
   REQUIRE(mixed.IsDeep());
   REQUIRE(mixed.GetCount() == 2);
   CHECK_FALSE(mixed.IsOr());
   CHECK(mixed.AsAt<Many>(0).IsOr());
   CHECK(mixed.AsAt<Many>(0).GetCount() == 2);
   CHECK(mixed.AsAt<Many>(1).IsPast());
}

TEST_CASE("Missing operands remain unresolved when an operation cannot handle them") {
   CHECK("? * 3"_code.Parse() == Many {Verbs::Multiply {3_real}.In(Many::Past())});
   CHECK("3 * ??"_code.Parse() == Many {Verbs::Multiply {Absorb, Many::Future()}.In(3_real)});
   const auto deferred = "? conjunct!4 ??"_code.Parse();
   REQUIRE(deferred.Is<Verb>());
   CHECK(deferred.As<Verb>().GetPrecedence() == 4);
   CHECK(deferred.As<Verb>().GetLHS().IsPast());
   CHECK(deferred.As<Verb>().GetRHS().IsFuture());
   const auto dispatch = "? do ??"_code.Parse();
   REQUIRE(dispatch.Is<Verb>());
   CHECK(dispatch.As<Verb>().GetLHS().IsPast());
   CHECK(dispatch.As<Verb>().GetRHS().IsFuture());

   Many past {2_real, 3_real};
   past.EnablePast();
   Verbs::Multiply multiply {4_real};
   multiply.In(past);
   REQUIRE_FALSE(Flow::ExecuteVerb({}, multiply, true));
   Verbs::Multiply missingFactor {Absorb, past};
   missingFactor.In(4_real);
   REQUIRE_FALSE(Flow::ExecuteVerb({}, missingFactor, true));
}

TEST_CASE("Conjunction appends once to an ordered list") {
   const auto folded = "1, 2, 3"_code.Parse();
   REQUIRE(folded == Many {1_real, 2_real, 3_real});
   Verbs::Conjunct append {3_real};
   REQUIRE(append.In(Many {1_real, 2_real}).Run());
   REQUIRE(append.GetOutput() == folded);
}

TEST_CASE("Conjunction executes with missing operands in AND and OR scopes") {
   for (bool isOr : {false, true}) {
      Verbs::Conjunct verb {Absorb, Many::Future()};
      verb.In(Many::Past());
      Many scope {Piecewise, verb};
      if (isOr)
         scope.EnableOr();

      // A missing LHS must not be replaced by the ambient context.
      Many output;
      bool skipVerbs = false;
      REQUIRE(Flow::Execute(scope, Many {7_real}, output, false, skipVerbs, true));
      REQUIRE(output.IsDeep());
      REQUIRE(output.GetCount() == 2);
      CHECK_FALSE(output.IsMissing());
      CHECK(output.AsAt<Many>(0).IsPast());
      CHECK(output.AsAt<Many>(1).IsFuture());
   }
}

TEST_CASE("Timed verbs execute in deadline order and can be replayed") {
   Temporal flow;
   for (Real time : {2_real, 1_real}) {
      Verbs::Conjunct key {10_real * time + 1_real};
      key.SetTime(time).In(10_real * time);
      flow.Push(key);
   }
   for (int pass = 0; pass < 2; ++pass) {
      if (pass) flow.Reset();
      Many result;
      REQUIRE(flow.Update(500ms, result));
      REQUIRE(result.IsEmpty());
      REQUIRE(flow.Update(2s, result));
      REQUIRE(result == Many {10_real, 11_real, 20_real, 21_real});
      result.Reset();
      REQUIRE(flow.Update(100ms, result));
      REQUIRE(result.IsEmpty());
   }
}

TEST_CASE("Periodic verbs retain their sub-flow between updates") {
   Temporal flow;
   {
      Verbs::Conjunct key {11_real};
      key.SetRate(2_real).In(10_real);
      flow.Push(key);
   }

   Many result;
   REQUIRE(flow.Update(16ms, result));
   REQUIRE(result.IsEmpty());
   REQUIRE(flow.Update(16ms, result));
   REQUIRE(result == Many {10_real, 11_real});
   result.Reset();
   REQUIRE(flow.Update(32ms, result));
   REQUIRE(result == Many {10_real, 11_real});
}

TEST_CASE("A temporal flow can dump an empty referenced context") {
   Many owner {Text {"owner"}};
   Many payload;
   Temporal flow;
   const auto type = MetaDataOf<Many const*>();
   CHECK(type.GetShortestUnambiguousToken() == type.GetName());
   CHECK_NOTHROW(flow.Push(&owner, &payload));
   CHECK_NOTHROW(flow.Dump());
}

SCENARIO("Parsing scripts with corner cases") {
   static MemoryState memoryState;

   static_assert(CT::Complete<Temporal>);

   // Required for constants, such as single, many, etc.                
   //(void) MetaOf<Index>();

   GIVEN("The script with line comments") {
      const auto code = "//some comment\n`plural` associate index::many //same line comment with no new line"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }
   
   GIVEN("The script with /**/ comments") {
      const auto code = "/*some comment*/`plural` /*inbetween*/ associate index::many /*bad comment at the end"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }
   
   GIVEN("The script: `plural` associate index::many") {
      const auto code = "`plural` associate index::many"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: `plural` associate(index::many)") {
      const auto code = "`plural` associate(index::many)"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: (`plural`) associate (index::many)") {
      const auto code = "(`plural`) associate (index::many)"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: (`plural`) associate (index::many)") {
      const auto code = "(`plural`) associate index::many"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: `plural` = index::many") {
      const auto code = "`plural` = index::many"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: `plural` = (index::many)") {
      const auto code = "`plural` = (index::many)"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: (`plural`) = (index::many)") {
      const auto code = "(`plural`) = (index::many)"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: (`plural`) = index::many") {
      const auto code = "(`plural`) = index::many"_code;
      Many const required = Verbs::Associate {Index::Many}.In("plural"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: `thing` associate { Entity(past?, future?) }") {
      const auto code = "`thing` associate { Entity(past?, future?) }"_code;
      Many const required = Verbs::Associate {" Entity(past?, future?) "_code}.In("thing"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: `things` associate(\"thing\", `plural`)") {
      const auto code = "`things` associate(\"thing\", `plural`)"_code;
      Many const required = Verbs::Associate {"thing"_txt, "plural"_txt}.In("things"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: `things` = (\"thing\", `plural`)") {
      const auto code = "`things` = (\"thing\", `plural`)"_code;
      Many const required = Verbs::Associate {"thing"_txt, "plural"_txt}.In("things"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ',' = ({number? >< number??} or single or \"and\")") {
      const Code code = "',' = ({number? >< number??} or single or \"and\")";
      Many argument {
         "number? >< number??"_code, 
         Index::Single, 
         "and"_txt
      };
      argument.EnableOr();
      Many const required = Verbs::Associate {Absorb, argument}.In(',');

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: create!-1(Verb(?, ??))") {
      const Code code = "create!-1(Verb(?, ??))";
      Many const required = Verbs::Create {
         Piecewise, Verb {Many::Past(), Many::Future()}
      }.SetPrecedence(-1);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: number    ?       ><       number ?? ") {
      const Code code = "number    ?       ><     number ?? ";
      Many source = Many::Past();
      source << MetaOf<AbstractNumber>();
      Many argument = Many::Future();
      argument << MetaOf<AbstractNumber>();
      Many const required = Verbs::Catenate {Absorb, argument}.In(source);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: `is` = (? = ??)") {
      const Code code = "`is` = (? = ??)";
      Many const package = Verbs::Associate {Absorb, Many::Future()}.In(Many::Past());
      Many const required = Verbs::Associate {Absorb, package}.In("is"_txt);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: .context = .Verb.??") {
      const Code code = ".context = .Verb.??";
      Many const package = Verbs::Select {Absorb, Many::Future()}
         .In(Verbs::Select {MetaOf<Verb>()});
      Many const required = Verbs::Associate {Absorb, package}
         .In(Verbs::Select {MetaOf<Tags::Context>()});

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: Create!-1(Verb(?(Number,DMeta,Recipe), ??(Number,DMeta,Recipe)))") {
      Many a1 = Many::Past();
      a1 << MetaOf<AbstractNumber>()
         << MetaOf<DMeta>()
         << MetaOf<Recipe>();

      Many a2 = Many::Future();
      a2 << MetaOf<AbstractNumber>()
         << MetaOf<DMeta>()
         << MetaOf<Recipe>();

      const Code code = "Create!-1(Verb(?(Number,DMeta,Recipe), ??(Number,DMeta,Recipe)))";
      Many const required = Verbs::Create {
         Piecewise, Verb {a1, a2}
      }.SetPrecedence(-1);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create Thing(User)") {
      const Code code = "? create Thing(User)";
      Many const required = Verbs::Create {
         Recipe::For<Thing>(MetaOf<User>())
      }.In(Many::Past());

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: (number? >< number??) or (? conjunct!4 ??)") {
      const Code code = "(number? >< number??) or (? conjunct!4 ??)";
      Many pastNumber = Many::Past();
      pastNumber << MetaOf<AbstractNumber>();
      Many futrNumber = Many::Future();
      futrNumber << MetaOf<AbstractNumber>();

      Verbs::Catenate catenate {Absorb, futrNumber};
      catenate.In(pastNumber);

      Verbs::Conjunct conjunct {Absorb, Many::Future()};
      conjunct.In(Many::Past());
      conjunct.SetPrecedence(4);

      Many required {catenate, conjunct};
      required.EnableOr();

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ?.Thing(User).??") {
      const Code code = "?.Thing(User).??";
      Many const required = Verbs::Select {Absorb, Many::Future()}
         .In(
            Verbs::Select {
               Recipe::For<Thing>(MetaOf<User>())
            }.In(Many::Past())
         );

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: name") {
      const Code code = "name";
      Many const required = MetaOf<Tags::Name>();

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? = ??") {
      const Code code = "? = ??";
      Many const required = Verbs::Associate {Absorb, Many::Future()}
         .In(Many::Past());

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: (? = ??) or (?.Thing(Session or User)) or (?.??)") {
      const Code code = "(? = ??) or (?.Thing(Session or User)) or (?.??)";

      Many sessionOrUser {MetaOf<Session>(), MetaOf<User>()};
      sessionOrUser.EnableOr();

      Verbs::Associate first {Absorb, Many::Future()};
      first.In(Many::Past());

      Verbs::Select second {Recipe::For<Thing>(Absorb, sessionOrUser)};
      second.In(Many::Past());

      Verbs::Select third {Absorb, Many::Future()};
      third.In(Many::Past());

      Many required {first, second, third};
      required.EnableOr();

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create ??") {
      const Code code = "? create ??";
      Many const required = Verbs::Create {Absorb, Many::Future()}
         .In(Many::Past());

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: single") {
      const Code code = "single";
      Many const required = Index::Single;

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: Thing(Universe, Window, Temporal)") {
      const Code code = "Thing(Universe, Window, Temporal)";
      Many const required = Recipe::For<Thing>(
         MetaOf<Universe>(),
         MetaOf<Window>(),
         MetaOf<Temporal>()
      );

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create name(Text??)") {
      const Code code = "? create name(Text??)";
      Many const required = Verbs::Create {Tags::Name::Future<Text>()}
         .In(Many::Past());

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create @ 1 ! 2 ^ 3 * 5 name(Text??)") {
      const Code code = "? create @ 1 ! 2 ^ 3 * 5 name(Text??)";
      Many const required = Verbs::Create {Tags::Name::Future<Text>()}
         .In(Many::Past())
         .SetTime(1_real)
         .SetPrecedence(2_real)
         .SetRate(3_real)
         .SetMass(5_real);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create @ 1.66 ! 2.11 ^ 3.22 * 5.33 name(Text??)") {
      const Code code = "? create @ 1.66 ! 2.11 ^ 3.22 * 5.33 name(Text??)";
      Many const required = Verbs::Create {Tags::Name::Future<Text>()}
         .In(Many::Past())
         .SetTime(1.66_real)
         .SetPrecedence(2.11_real)
         .SetRate(3.22_real)
         .SetMass(5.33_real);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create@0.2!0.1^0.3*0.4 name(Text??)") {
      const Code code = "? create@0.2!0.1^0.3*0.4 name(Text??)";
      Many const required = Verbs::Create {Tags::Name::Future<Text>()}
         .In(Many::Past())
         .SetTime(0.2_real)
         .SetPrecedence(0.1_real)
         .SetRate(0.3_real)
         .SetMass(0.4_real);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create@1!2^3*4 name(Text??)") {
      const Code code = "? create@1!2^3*4 name(Text??)";
      Many const required = Verbs::Create {Tags::Name::Future<Text>()}
         .In(Many::Past())
         .SetTime(1_real)
         .SetPrecedence(2_real)
         .SetRate(3_real)
         .SetMass(4_real);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create@1.66!2.22^0.04*0.05 name(Text??)") {
      const Code code = "? create@1.66!2.22^0.04*0.05 name(Text??)";
      Many const required = Verbs::Create {Tags::Name::Future<Text>()}
         .In(Many::Past())
         .SetTime(1.66_real)
         .SetPrecedence(2.22_real)
         .SetRate(0.04_real)
         .SetMass(0.05_real);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create@0.2!0.3^0.4*0.5 name(Text??)") {
      const Code code = "? create@0.2!0.3^0.4*0.5 name(Text??)";
      Many const required = Verbs::Create {Tags::Name::Future<Text>()}
         .In(Many::Past())
         .SetTime(0.2_real)
         .SetPrecedence(0.3_real)
         .SetRate(0.4_real)
         .SetMass(0.5_real);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: ? create@-0.2!-0.3^-0.4*-0.5 name(Text??)") {
      const Code code = "? create@-0.2!-0.3^-0.4*-0.5 name(Text??)";
      Many const required = Verbs::Create {Tags::Name::Future<Text>()}
         .In(Many::Past())
         .SetTime(-0.2_real)
         .SetPrecedence(-0.3_real)
         .SetRate(-0.4_real)
         .SetMass(-0.5_real);

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
      }
   }

   GIVEN("The script: Input(`test`, 6, yes)") {
      const Code code = "Input(`test`, 6, yes)";
      Many const required = Tags::Input {"test"_txt, 6_real, true};

      WHEN("Parsed") {
         const auto parsed = code.Parse();
         DumpResults(code, parsed, required);
         REQUIRE(parsed == required);
         REQUIRE(parsed.GetCount() == 1);
         REQUIRE(parsed.IsExact<Tag>());
         REQUIRE(parsed.Get<Tag>()->IsExact<Many>());
         REQUIRE(parsed.Get<Tag>()->GetCount() == 3);
         REQUIRE(parsed.Get<Tag>()->GetAt<Many>(0)->IsExact<Text>());
         REQUIRE(parsed.Get<Tag>()->GetAt<Many>(1)->IsExact<Real>());
         REQUIRE(parsed.Get<Tag>()->GetAt<Many>(2)->IsExact<bool>());
         REQUIRE(*parsed.Get<Tag>()->GetAt<Many>(0) == Text {"test"});
         REQUIRE(*parsed.Get<Tag>()->GetAt<Many>(1) == 6_real);
         REQUIRE(*parsed.Get<Tag>()->GetAt<Many>(2) == true);
      }
   }

   REQUIRE(memoryState.Assert());
   REQUIRE_FALSE(Allocator::CollectGarbage());
}