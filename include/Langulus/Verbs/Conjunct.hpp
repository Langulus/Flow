///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include <Langulus/TVerb.hpp>
#include <Langulus/CT/Serializer.hpp>


///                                                                           
/// MARK: Conjunct/Disjunct                                                   
/// Either combines LHS and RHS as one AND container, or separates them       
/// as one OR container. Does only shallow copying.                           
LANGULUS_DEFINE_OPERATOR(Conjunct, Disjunct, Serial::And.Token, Serial::Or.Token, 1,
   "Either combines LHS and RHS as one AND container, or separates them "
   "as one OR container (does only shallow copying)",
   Annies::Many
);


namespace Langulus::CTTI
{
   /// Perform conjunction/disjunction in a deep container                    
   LglsImplementAbilitiesFor(Annies::Many) {
      using Can = Verbs::Conjunct;

      /// Binary dispatcher                                                   
      static bool Default(Annies::Many const& lhs, Verbs::Conjunct& verb) {
         Many joined;
         if (verb.GetMass() < 0)
            joined.EnableOr();
            
         joined.Compose(lhs);
         joined.Compose(verb.GetRHS());

         verb << Abandon(joined);
         return true;
      }
   };
}