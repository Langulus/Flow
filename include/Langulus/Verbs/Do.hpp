///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include <Langulus/TVerb.hpp>
#include <Langulus/TTag.hpp>
#include <Langulus/Flow/Export.hpp>
#include <Langulus/CT/Able.hpp>
//#include "Langulus/CT/Executable.hpp"
//#include "Langulus/CT/Deep.hpp"


///                                                                           
/// MARK: Do/Undo                                                             
///   Serves as a level of indirection between context and verb.              
/// When added as an ability to a thing, that thing can now route all         
/// verbs through itself, before executing them (or not). It basically        
/// states that the entity has the ability to "do things differently".        
/// Useful for implementing dispatchers, debuggers, interpreters of entire    
/// flows, etc.                                                               
///   For example, in the game Mindmaze, the maze is essentially              
/// an interpreter that converts a script into a maze. Different verbs        
/// do completely different things in that context - they attach hallways,    
/// rooms, place stuff in the rooms, etc. All events that happen to a         
/// maze object go through the maze's Do ability and get interpreted          
/// accordingly to the local rules.                                           
///   @attention this verb goes through all branches without doing            
///      any short-circuiting.                                                
LANGULUS_DEFINE_VERB(Do, Undo, 0, 
   "An indirection between context and flow. "
   "Not short-circuited."
);


namespace Langulus::Flow
{
   ///                                                                        
   /// Tools for executing containers as flows                                
   ///                                                                        
   LANGULUS_API(FLOW)
   bool Execute(Many const&, Many const&, Many& output, bool integration, bool& skipVerbs, bool silent = false);
   LANGULUS_API(FLOW)
   bool ExecuteVerb(Many const&, Verb&, bool silent = false);
   LANGULUS_API(FLOW)
   bool IntegrateVerb(Many const&, Verb&, bool silent = false);
}

namespace Langulus::CTTI
{
   /// Perform any flow in a deep context by dispatching the argument to      
   /// each subcontainer, preserving hierarchy in the outputs. Example:       
   ///    {1 or 2 or 3} add 1 --> {{1 add 1} or {2 add 1} or {3 add 1}}       
   ///                         resulting in:                                  
   ///                         {2 or 3 or 4}                                  
   /// On some rare occasions, the arguments will be executed directly on     
   /// the context, if verbs were implemented for Annies::Many. Such verbs    
   /// are Conjunct/Disjunct, for example.                                    
   LglsImplementAbilitiesFor(Annies::Many) {
      using Can = Verbs::Do;

      /// Binary dispatcher                                                   
      static bool Default(Annies::Many const& lhs, Verbs::Do& verb) {
         // The verb(s) we'll be executing                              
         const auto flow = verb.GetRHS();
         // The place were the results of execution will go             
         auto& output = verb.GetOutput();

         // First we check if we can execute the flow in 'lhs'          
         bool unusedSkipVerbslhs = false;
         if (Flow::Execute(flow, lhs, output, false, unusedSkipVerbslhs, false))
            return true;

         // If reached, then we proceed with dispatching and executing  
         // inside 'lhs's elements themselves.                          
         output = Many::CopyStates(lhs);

         // What kind of data does 'mContext' hold? Is it capable of    
         // dispatching? If so, do that and ignore anything else.       
         // This is where deep containers get nested before executing   
         // any verbs. The verb's argument will get eventually run in   
         // a context that cares about it.                              
         auto resolver = lhs.GetType().GetOrigin().GetResolver();
         if (not resolver) {
            // No resolver is available, which means no dynamic_casts,  
            // so all types are just as they appear, and we can check   
            // all of them for abilities once.                          
            auto& abilities = lhs.GetType().GetOrigin().GetVerbs();
            auto found_dispatcher = abilities.find(MetaVerbOf<Verbs::Do>().GetDefinition());
            if (found_dispatcher != abilities.end() and found_dispatcher->second.binary) {
               // Custom reflected dispatcher is available.             
               // It's your responsibility to implement it adequately.  
               // Keep in mind, that once you declare a custom Do for   
               // your type, you no longer rely on reflected bases'     
               // verbs or default verbs. You must invoke those by      
               // yourself in your dispatcher - the custom dispatcher   
               // provides full control!                                
               auto dispatch = Verbs::Do::Like(verb);
               size_t successCount = 0;
               for (auto handle : lhs) {
                  if (found_dispatcher->second.binary(handle.GetDense().data, reinterpret_cast<Verb&>(dispatch))) {
                     output.Compose(Move(dispatch.GetOutput()));
                     ++successCount;
                     dispatch.Clear();
                  }
               }
               return successCount > 0;
            }

            //                                                          
            // If reached, then contained type has no dispatcher. Time  
            // to run the verb's argument inside whatever context there 
            // is. Thing is, the argument might contain a whole         
            // hierarchy of verbs, and we must preserve that.           
            size_t successCount = 0;
            for (auto handle : lhs) {
               //TODO magic bools here. maybe carry state with verbs and use it as arguments here?
               bool unusedSkipVerbs = false;
               // LOCAL (not upstream): Refer, not Absorb - lhs is const and keeps
               // its references; absorbing drops one per element when the
               // temporary dies ("Resurrecting a disused allocation").
               if (Flow::Execute(flow, Many {Refer(handle)}, output, false, unusedSkipVerbs, false))
                  ++successCount;
            }
            return successCount > 0;
         }
         else {
            // Type is resolvable - probably abstract pointer. This     
            // means that each element must be resolved to its concrete 
            // type using dynamic_cast, and might end up possessing     
            // completely different abilities.                          
            const auto flow = verb.GetRHS();
            size_t successCount = 0;
            for (auto handle : lhs) {
               auto resolved = resolver(handle.GetDense().data);
               auto& abilities = resolved.type.GetVerbs();
               auto found_dispatcher = abilities.find(MetaVerbOf<Verbs::Do>().GetDefinition());
               if (found_dispatcher != abilities.end() and found_dispatcher->second.binary) {
                  // Custom reflected dispatcher is available           
                  auto dispatch = Verbs::Do::Like(verb);
                  if (found_dispatcher->second.binary(resolved.data, reinterpret_cast<Verb&>(dispatch))) {
                     output.Compose(Move(dispatch.GetOutput()));
                     ++successCount;
                  }
               }
               else {
                  // No dispatcher for that particular resolved element 
                  //TODO magic bools here. maybe carry state with verbs and use it as arguments here?
                  bool unusedSkipVerbs = false;
                  if (Flow::Execute(flow, Many {Absorb, resolved}, output, false, unusedSkipVerbs, false))
                     ++successCount;
               }
            }
            return successCount > 0;
         }
      }

      /// Unary dispatcher                                                    
      /*static bool Default(Verbs::Do& verb) {
         if (verb.GetCount() != 1 or not verb.Is<Verb>() or not verb.GetLHS().IsEmpty()) {
            // No a unary verb                                          
            return false;
         }

         // Use
         auto& argument = verb.As<Verb>();
         return Default(argument.GetRHS(), argument.Fork());
      }*/
   };
   
   static_assert(CT::AbleBinary<Annies::Many, Verbs::Do>);
   //static_assert(CT::AbleUnary<Annies::Many, Verbs::Do>);

   /// Execute a flow inside a tag, and preserve that tag. Example:           
   ///         tag(1 or 2) add 1 --> tag({1 add 1} or {2 add 1})              
   ///                         resulting in:                                  
   ///                          tag(2 or 3)                                   
   LglsImplementAbilitiesFor(Annies::Tag) {
      using Can = Verbs::Do;
      using Tag = Annies::Tag;

      static bool Default(Tag const& tag, Verbs::Do& verb) {
         Langulus::InvokeAbility(tag.GetData(), verb);
         verb.GetOutput() = Tag::From(tag, Move(verb.GetOutput()));
         return true;
      }
   };
}

namespace Langulus::Annies
{
   /// Execute a verb.                                                        
   /// Implemented in Langulus::Flow, as it requires some prime verbs         
   /// being defined, such as Verbs::Do.                                      
   ///   @attention running a verb from here assumes that it has been already 
   ///      integrated. There is no environmental information in order to     
   ///      link missing symbols.                                             
   template<class V>
   bool TVerb<V>::Run() {
      if (IsDone()) 
         return true;
         
      if (not mContext) {
         if (this->IsEmpty())
            return false;  // Nothing and nowhere to execute            

         // Context is empty and doesn't have any relevant states,      
         // and execution happens only in unary mode by using           
         // verb argument as the context. This sometimes happens with   
         // unary operators, like -5. Since 5 is a number, unary        
         // subtraction on numbers will be sought and executed.         
         // Another example is selecting global objects, like the       
         // logger, by using `.logger`.                                 
         auto unary = Fork();
         unary.mContext = GetRHS();
         if (unary.Run()) {
            mOutput = Abandon(unary.mOutput);
            Done(unary.GetSuccesses());
            return true;
         }
         return false;
      }

      // Dispatcher for Many should always exist                        
      bool succeeded;
      if (this->template IsVerb<Verbs::Do>())
         succeeded = Langulus::InvokeAbility(mContext, reinterpret_cast<Verbs::Do&>(*this));
      else {
         // The dispatcher supplies the context, including when it delegates
         // to a part. An explicit LHS here would override that context.
         Verbs::Do temporary(Piecewise, Verb::Like(*this));
         succeeded = Langulus::InvokeAbility(mContext, temporary);
         mOutput = Abandon(temporary.GetOutput());
      }
      if (succeeded and not IsDone())
         Done();
      return succeeded;
   }

   /// Execute the verb in unary mode (ignores context).                      
   /// The ability is determined by the contents of the argument instead.     
   /// Useful for instantiating constants, unary operations, etc.             
   /// Implemented in Langulus::Flow, as it requires some prime verbs         
   /// being defined, such as Verbs::Do.                                      
   /*template<class V>
   bool TVerb<V>::RunUnary() {
      // Dispatcher for argument type should always exist               
      using A = decltype(GetRHS());
      if constexpr (::std::is_same_v<V, Verbs::Do>)
         return Langulus::InvokeAbilityUnary<A>(reinterpret_cast<Verbs::Do&>(*this));
      else {
         if (this->template IsVerb<Verbs::Do>())
            return Langulus::InvokeAbilityUnary<A>(reinterpret_cast<Verbs::Do&>(*this));
         else {
            Verbs::Do temporary(Piecewise, *this);
            bool result = Langulus::InvokeAbilityUnary<A>(temporary);
            mOutput = Abandon(temporary.GetOutput());
            return result;
         }
      }
   }*/
}