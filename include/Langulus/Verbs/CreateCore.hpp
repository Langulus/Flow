///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include <Langulus/Recipe.hpp>
#include <Langulus/TVerbCore.hpp>
#include <Langulus/Flow/API.hpp>
#include <Langulus/CT/Able.hpp>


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


namespace Langulus::Flow::Inner
{
   LANGULUS_API(FLOW)
   bool DefaultCreateRecipe(Annies::Recipe const&, Verbs::Create&);
}

namespace Langulus::CTTI
{
   /// Instantiate a data type from a recipe                                  
   LglsImplementAbilitiesFor(Annies::Recipe) {
      using Can = Verbs::Create;

      /// Used to instantiate data that doesn't require producers.            
      /// Assumed unary (verb arguments are ignored)                          
      static bool Default(Annies::Recipe const& recipe, Verbs::Create& verb) {
         return Flow::Inner::DefaultCreateRecipe(recipe, verb);
      }
   };
}
