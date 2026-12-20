///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include "Code.hpp"
#include "Time.hpp"
#include "Flow/Entangled.hpp"
#include "Flow/Missing.hpp"
#include "Flow/Redundant.hpp"
#include <Langulus/TMap.hpp>
#include <Langulus/TMany.hpp>
#include <Langulus/TRef.hpp>
#include <Langulus/TTag.hpp>
#include <Langulus/Recipe.hpp>


namespace Langulus::Flow
{
   ///                                                                        
   /// MARK: Temporal flow                                                    
   ///                                                                        
   ///   Gives temporality to anything, by providing a time gradient. Can be  
   /// used to select time points and temporal context.                       
   ///   It registers all executed verbs and automatically executes them on   
   /// update, if periodic or delayed. It has buckets for verbs that occur at 
   /// specific time and/or period. An analogy for a flow is a git repository 
   /// where you record all changes (executed actions). You can, therefore,   
   /// fork, branch, etc...                                                   
   ///   The flow can also act as a session serializer - you can use it to    
   /// record the sequence you used to make your game, play your game, or     
   /// truly anything you can imagine, that can be described by a sequence    
   /// of actions. Which is practically everything there is.                  
   ///   You can execute scripts with missing future/past elements in         
   /// them, which means that the temporal flow acts as a time-based linker,  
   /// that actively seeks the past and future inputs for suitable data to    
   /// complete your scripts at runtime.                                      
   struct Temporal final {
   protected:
      friend struct Missing;
      friend struct MissingPast;
      friend struct MissingFuture;

      // Parent flow                                                    
      Temporal* mParent {};
      // The time at which this flow started                            
      Time mStart;
      // The time at which current flow execution happens               
      Time mNow;
      // The time at which current previous flow execution happened     
      Time mPrevTime;

      // Period that corresponds to a unit of Charge::mTime             
      Time mTimePeriod = 1s;
      // Period that corresponds to a unit of Charge::mRate             
      Time mRatePeriod = 16ms;

      // Priority stack, i.e. hierarchy of events that happen once      
      Many mPriorityStack;

      // A reference to the top future point                            
      // Future points are hierarchical, and from there you can crawl   
      // to any other missing future in the hierarchy                   
      MissingFuture* mFuture = nullptr;

      // Verb temporal stack, i.e. events that happen at specific time  
      // Each unit of time is equal to one mTimePeriod                  
      TMapSorted<Real, Temporal*> mTimeStack;
      // Verb frequency stack, i.e. events that happen periodically     
      // Each unit of time is equal to one mRatePeriod                  
      TMapUnsorted<Real, Temporal*> mFrequencyStack;

      // An array of entanglement points                                
      TMany<Entanglement*> mEntanglements;

   public:
      LANGULUS_API(FLOW) Temporal();
      LANGULUS_API(FLOW) Temporal(Temporal*);

      LANGULUS_API(FLOW) Temporal(Temporal&&) noexcept = default;
      LANGULUS_API(FLOW) Temporal(Temporal const&) noexcept = default;
      LANGULUS_API(FLOW) ~Temporal() = default;
      LANGULUS_API(FLOW) Temporal& operator = (Temporal&&) noexcept = default;
      LANGULUS_API(FLOW) Temporal& operator = (Temporal const&) noexcept = default;

      LANGULUS_API(FLOW) operator Code() const;
      LANGULUS_API(FLOW) operator Text() const;

      LANGULUS_API(FLOW)
      bool operator == (Temporal const&) const;

      LANGULUS_API(FLOW) bool IsValid() const;

      LANGULUS_API(FLOW) Time GetUptime() const;
      LANGULUS_API(FLOW) Time GetDeltaTime() const;

      LANGULUS_API(FLOW) void Merge(Temporal /*const*/&);

      template<CT::NotVoid...TN> requires (sizeof...(TN) >= 1)
      Many Push(TN&&...tn) {
         Many result;
         (result.Compose(PushInner(LglsFwd(tn))), ...);
         return result;
      }

      LANGULUS_API(FLOW) void Reset();
      LANGULUS_API(FLOW) bool Update(Time, Many&);
      LANGULUS_API(FLOW) void Dump() const;

      /// Resolve past placeholders into a fresh scope without scheduling it  
      LANGULUS_API(FLOW) static Many BindPast(Many const& scope, Many const& past);

   protected:
      LANGULUS_API(FLOW) static Many Compile(Many const&, Real priority = 0);
      LANGULUS_API(FLOW) /*static*/ bool PushFutures(Many const&, MissingFuture&, Ref<Entanglement> const&) noexcept;

      LANGULUS_API(FLOW) void Link(Many const&, Ref<Entanglement> const&);
      LANGULUS_API(FLOW) void LinkRelative(Many const&, Verb const&, Ref<Entanglement> const&);
      LANGULUS_API(FLOW) Many PushInner(Many);

      void ResetInner(Many&);
      static bool DumpInner(Many const&, bool newline, bool& first);
      static void DumpSeparator(Many const&, bool newline, bool& first);
      static void DumpMissing(Missing const&);
      static void DumpVerb(Verb const&);
      static void DumpTag(Tag const&);
      static void DumpRecipe(Recipe const&);
   };
}

LANGULUS_MORPHISM(Flow::Temporal, Annies::Text, Flow::Code);

namespace Langulus
{
   using Flow::Temporal;
}