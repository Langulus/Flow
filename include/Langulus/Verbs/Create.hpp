///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include <Langulus/Any.hpp>
#include <Langulus/Neat.hpp>
#include <Langulus/TVerb.hpp>


///                                                                           
/// MARK: Create/Destroy verb                                                 
/// Used for allocating new elements. If the type you're creating has         
/// a producer, you need to execute the verb in the appropriate context.      
/// Otherwise you can produce items even at compile-time when used as unary   
/// inside a recipe.                                                          
LANGULUS_DEFINE_VERB(Create, Destroy, 1000,
   "Used for allocating new elements of any kind. "
   "If the type you're creating has a producer, "
   "you need to have that producer in the current context. "
   "That producer will be created automatically for you, "
   "if context allows for it",
   Annies::Recipe
);


namespace Langulus::CTTI
{
   /// Instantiate a data type from a recipe                                  
   LglsImplementAbilitiesFor(Annies::Recipe) {
      using Can = Verbs::Create;

      /// Used to instantiate data that doesn't require producers.            
      /// Assumed unary (verb arguments are ignored)                          
      static bool Default(Annies::Recipe const& recipe, Verbs::Create& verb) {
         LglsAssumeDev(verb.GetRHS().IsEmpty(),
            "Should be unary");
         LglsAssumeDev(not recipe.GetTarget().GetProducer(),
            "Recipe requires runtime creation");
         LglsAssumeDev(not recipe.IsMissingDeep(),
            "Recipe has to be solved first");
         LglsAssumeDev(recipe.GetCharge().mass * verb.GetMass() >= 0,
            "Destruction can't be performed without context from which to remove");

         size_t count = size_t(recipe.GetCharge().mass);
         if (not count)
            return true;

         auto created = Annies::Many::Typed(recipe.GetTarget());
         const auto arguments = Annies::Neat {recipe.GetDescriptor()};
         if (arguments) {
            // Describe-construct                                       
            for (size_t i = 0; i < count; ++i)
               created.Insert(Describe(arguments));
         }
         else {
            // Default-construct                                        
            created.InsertDefault(count);
         }

         // Commit and satisfy even if nothing was inserted             
         verb << Abandon(created);
         return true;
      }
   };
}
