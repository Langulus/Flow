///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include <Langulus/TVerb.hpp>
#include <Langulus/Annies/Functional/Insert.hpp>
#include <Langulus/CT/Serializer.hpp>


///                                                                           
/// MARK: Conjunct/Disjunct                                                   
/// Either combines LHS and RHS as one AND container, or separates them       
/// as one OR container. Does only shallow copying.                           
/// Missing operands are kept as independent branches, with their filters.    
LANGULUS_DEFINE_OPERATOR(Conjunct, Disjunct, Serial::And.Token, Serial::Or.Token, 1,
   "Either combines LHS and RHS as one AND container, or separates them "
   "as one OR container (does only shallow copying)",
   Annies::Many
);

namespace Langulus::Flow::Inner
{
   inline void JoinConjunctOperands(Many& lhs, Many const& rhs, bool disjunct) {
      const auto needsBranch = [disjunct](Many const& operand) {
         return operand.IsMissing()
             or (operand.GetCount() > 1 and operand.IsOr() != disjunct);
      };

      const bool branchRhs = needsBranch(rhs);
      if (needsBranch(lhs) or (branchRhs and lhs.IsValid() and not lhs.IsDeep()))
         lhs = Many {Piecewise, Move(lhs)};

      if (disjunct)
         lhs.EnableOr();
      if (branchRhs)
         lhs.Insert(rhs);
      else
         lhs.Compose(rhs);

      // Absorbing the first operand or deepening may change the outer  
      // state.                                                         
      if (disjunct)
         lhs.EnableOr();
      else
         lhs.DisableOr();
   }
}

namespace Langulus::CTTI
{
   /// Perform conjunction/disjunction in a deep container                    
   LglsImplementAbilitiesFor(Annies::Many) {
      using Can = Verbs::Conjunct;

      /// Binary dispatcher                                                   
      static bool Default(Annies::Many const& lhs, Verbs::Conjunct& verb) {
         Many joined = lhs;
         Flow::Inner::JoinConjunctOperands(joined, verb.GetRHS(), verb.GetMass() < 0);
         verb << Abandon(joined);
         return true;
      }
   };
}