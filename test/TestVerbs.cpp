///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include "Common.hpp"
#include <Langulus/Text.hpp>
#include <Langulus/Code.hpp>
#include <Langulus/Verbs/SelectCore.hpp>
#include <Langulus/Verbs/CreateCore.hpp>
#include <Langulus/Verbs/Create.hpp>
#include <Langulus/Verbs/Select.hpp>
#include <Langulus/Verbs/Do.hpp>

struct VerbTestProduct {
   explicit VerbTestProduct(Describe&&) {}
};

TEST_CASE("Select serializes after including its core header") {
   Verbs::Select select;
   Text text;
   REQUIRE(Serialize(select, text));
   REQUIRE(text == ".");
}

TEST_CASE("Create retains its recipe ability with the core header") {
   static_assert(CT::AbleBinary<Recipe, Verbs::Create>);
   static_assert(CT::AbleBinary<Many, Verbs::Do>);
   static_assert(CT::AbleBinary<Tag, Verbs::Do>);

   auto recipe = Recipe::For<VerbTestProduct>();
   Verbs::Create create;
   REQUIRE(InvokeAbility(recipe, create));
   REQUIRE(create.GetOutput().Is<VerbTestProduct>());
   REQUIRE(create.GetOutput().GetCount() == 1);

   const auto& abilities = MetaDataOf<Recipe>().GetOrigin().GetVerbs();
   const auto found = abilities.find(MetaVerbOf<Verbs::Create>().GetDefinition());
   REQUIRE(found != abilities.end());
   REQUIRE(found->second.binary);
   Verbs::Create reflected;
   REQUIRE(found->second.binary(&recipe, reinterpret_cast<LangulusVerb*>(&reflected)));
   REQUIRE(reflected.GetOutput().Is<VerbTestProduct>());

   recipe.SetMass(0);
   Verbs::Create empty;
   REQUIRE(InvokeAbility(recipe, empty));
   REQUIRE(empty.GetOutput().IsEmpty());
}


SCENARIO("Text capsulation in verbs") {
   static MemoryState memoryState;

   /*static_assert(CT::Stringifiable<Verb>,
      "Verb must be convertible to Text");
   static_assert(CT::Convertible<Verb, Code>,
      "Verb must be convertible to Code");

   static_assert(CT::Stringifiable<Thing>,
      "Thing must be convertible to Text");
   static_assert(CT::Convertible<Thing, Text>,
      "Thing must be convertible to Text");*/

   GIVEN("A templated utf8 text container containing literal") {
      Text text = "tests";

      WHEN("Wrapped inside a verb's output") {
         Verb wrapper = Verbs::Do().SetOutput(&text);
         Verb wrapper2 = wrapper;
         REQUIRE(text.GetUses() == 0);
         REQUIRE(text == "tests");

         wrapper.Reset();
         wrapper2.Reset();
         REQUIRE(text.GetUses() == 0);
         REQUIRE(text == "tests");
      }

      WHEN("Wrapped inside a verb's argument") {
         Verbs::Do wrapper {&text};
         REQUIRE(text.GetUses() == 0);
         REQUIRE(text == "tests");

         wrapper.Reset();
         REQUIRE(text.GetUses() == 0);
         REQUIRE(text == "tests");
      }

      WHEN("Wrapped inside a verb's source") {
         Verb wrapper = Verbs::Do().In(&text);
         REQUIRE(text.GetUses() == 0);
         REQUIRE(text == "tests");

         wrapper.Reset();
         REQUIRE(text.GetUses() == 0);
         REQUIRE(text == "tests");
      }

      WHEN("Wrapped everywhere inside a verb") {
         Verb wrapper = Verbs::Do(&text).In(&text).SetOutput(&text);
         REQUIRE(text.GetUses() == 0);
         REQUIRE(text == "tests");

         wrapper.Reset();
         REQUIRE(text.GetUses() == 0);
         REQUIRE(text == "tests");
      }
   }

   GIVEN("A templated utf8 text container") {
      Text text = Clone {"tests"};

      WHEN("Wrapped inside a verb's output") {
         Verb wrapper = Verbs::Do().SetOutput(&text);
         Verb wrapper2 = wrapper;
         REQUIRE(text.GetUses() == 1);
         REQUIRE(text == "tests");

         wrapper.Reset();
         wrapper2.Reset();
         REQUIRE(text.GetUses() == 1);
         REQUIRE(text == "tests");
      }

      WHEN("Wrapped inside a verb's argument") {
         Verbs::Do wrapper {&text};
         REQUIRE(text.GetUses() == 1);
         REQUIRE(text == "tests");

         wrapper.Reset();
         REQUIRE(text.GetUses() == 1);
         REQUIRE(text == "tests");
      }

      WHEN("Wrapped inside a verb's source") {
         Verb wrapper = Verbs::Do().In(&text);
         REQUIRE(text.GetUses() == 1);
         REQUIRE(text == "tests");

         wrapper.Reset();
         REQUIRE(text.GetUses() == 1);
         REQUIRE(text == "tests");
      }

      WHEN("Wrapped everywhere inside a verb") {
         Verb wrapper = Verbs::Do(&text).In(&text).SetOutput(&text);
         REQUIRE(text.GetUses() == 1);
         REQUIRE(text == "tests");

         wrapper.Reset();
         REQUIRE(text.GetUses() == 1);
         REQUIRE(text == "tests");
      }
   }

   GIVEN("A default-initialized select verb") {
      Verbs::Select test;

      WHEN("Stringified") {
         Text toText;
         REQUIRE(Langulus::Serialize(test, toText));

         Flow::Code toCode;
         REQUIRE(Langulus::Serialize(test, toCode));

         REQUIRE(toText == toCode);
         REQUIRE(toText == ".");
      }
   }

   REQUIRE(memoryState.Assert());
   REQUIRE_FALSE(Allocator::CollectGarbage());
}
