///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include <Langulus/Logger.hpp>
#include <Langulus/Flow/Missing.hpp>
#include <Langulus/Flow/Redundant.hpp>

#include <Langulus/Except.hpp>
#include <Langulus/TTag.hpp>
#include <Langulus/Neat.hpp>
#include <Langulus/Recipe.hpp>
#include <Langulus/SerializeText.hpp>

#include <Langulus/Verbs/Do.hpp>
#include <Langulus/Verbs/Conjunct.hpp>
#include <Langulus/Verbs/Interpret.hpp>
#include <Langulus/Verbs/Create.hpp>
#include <Langulus/Verbs/Select.hpp>

#include <Langulus/Annies/Functional/ForEach.hpp>
#include <Langulus/Annies/Functional/Compare.hpp>
#include <Langulus/Annies/Functional/Insert.hpp>
#include <Langulus/Annies/Functional/Deepen.hpp>

#define LglsVerboseEnabled 1
#include <Langulus/Logger/ToggleVerbose.hpp>

/*#if 0
   #define VERBOSE(...)      Logger::Verbose(__VA_ARGS__)
   #define VERBOSE_TAB(...)  const auto tab = Logger::VerboseTab(__VA_ARGS__)
#else
   #define VERBOSE(...)      LANGULUS(NOOP)
   #define VERBOSE_TAB(...)  LANGULUS(NOOP)
#endif

#define FLOW_ERRORS(...)  Logger::Error(__VA_ARGS__)*/

using namespace Langulus;

namespace Langulus::Flow::Inner
{
   bool DefaultCreateRecipe(Annies::Recipe const& recipe, Verbs::Create& verb) {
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

   bool DefaultDoMany(Annies::Many const& lhs, Verbs::Do& verb) {
      if (lhs.IsMissing() or verb.IsMissing())
         return false;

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
      auto resolver = lhs.GetType().GetResolver();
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

   bool DefaultDoTag(Annies::Tag const& tag, Verbs::Do& verb) {
      Langulus::InvokeAbility(tag.GetData(), verb);
      verb.GetOutput() = Tag::From(tag, Move(verb.GetOutput()));
      return true;
   }
}

namespace
{
/// Nested AND scope execution                                                
bool ExecuteAND(
   Many const& flow, Many const& environment, Many& output,
   const bool integrate, bool& skipVerbs, const bool silent
) {
   LglsAssumeDev(not flow.IsSparse(), "Can't execute sparse flows");
   size_t executed = 0;
   if (flow.IsDeep()) {
      executed = flow.ForEach([&](Many const& block) {
         // Nest if deep                                                
         Many local;
         if (not Flow::Execute(block, environment, local, integrate, skipVerbs, silent)) {
            if (silent)
               throw Exception("Deep AND failure");
            else
               LglsError("Deep AND failure: ", flow);
         }

         output.Compose(Abandon(local));
      });
   }
   else {
      const auto executeMissing = [&](Flow::Missing const& missing) {
         Many local;
         if (not Flow::Execute(missing.mContent, environment, local, integrate, skipVerbs, silent)) {
            if (silent)
               throw Exception("Missing point failure");
            else
               LglsError("Missing point failure: ", flow);
         }

         output.Compose(Abandon(local));
      };
      executed = flow.ForEach(
         [&](Flow::MissingPast const& missing) { executeMissing(missing); },
         [&](Flow::MissingFuture const& missing) { executeMissing(missing); },
         [&](Tag const& tag) {
            // Nest if tags, but retain each tag                    
            if (tag.IsMissing()) {
               // Never touch missing stuff, only propagate it          
               output.Compose(tag);
               return;
            }

            Many local;
            if (not Flow::Execute(tag.GetData(), environment, local, integrate, skipVerbs, silent)) {
               if (silent)
                  throw Exception("Tag AND failure");
               else
                  LglsError("Tag AND failure: ", flow);
            }

            output.Compose(Tag::From(tag, Absorb, Abandon(local)));
         },
         [&](Recipe const& recipe) {
            // Nest if recipes, but retain each recipe                  
            LglsVerbose(Verbose, "Executing recipe: ", recipe);

            Many local;
            if (not Flow::Execute(recipe.GetDescriptor(), environment, local, integrate, skipVerbs, silent)) {
               if (silent)
                  throw Exception("Recipe AND failure");
               else
                  LglsError("Recipe AND failure: ", flow);
            }

            /*auto solved = Recipe::From(recipe, Absorb, Abandon(local));

            // We can attempt an implicit Verbs::Create to make         
            // the data at compile-time. Allowed only if no producer    
            // was specified and if recipe is not flow-dependent.    
            if (not recipe.GetTarget().GetProducer()) {
               Verbs::Create creator {&solved};
               if (creator.Run()) {
                  output.Compose(Abandon(creator.GetOutput()));
                  return;
               }
            }*/ //TODO hmm, good question? i think this shouldn't be 
                //TODO attempted automatically, instead required only when
                //TODO calling create explicitly - then the Create is propagated to all
                //TODO inner recipes
            
            // Otherwise just propagate                                 
            //output.Compose(Abandon(solved));
            output.Compose(Recipe::From(recipe, Absorb, Abandon(local)));
         },
         [&](Neat const& neat) {
            (void)neat;
            // And order-independent container                       
            // Make a shallow copy of the Neat, and strip all        
            // verbs from it. Some of them might get reinserted, if  
            // missing, but generally they will be substituted with  
            // the corresponding results                             
            LglsVerbose(Verbose, "Executing neat: ", neat);
            /*Neat local = neat;
            local.template RemoveData<Verb>();
            LglsVerbose(Verbose, "Executing neat (verbs stripped): ", local);

            local.ForEach(
               [&](Verb const& constVerb) {
                  if (constVerb.IsMissing()) {
                     // Never touch missing stuff, only propagate it 
                     local << constVerb;
                     return;
                  }

                  // Execute all verbs, push their outputs to the    
                  // local shallow-copied recipe                  
                  auto verb = Verb::FromMeta(
                     constVerb.GetVerb(),
                     constVerb.GetRHS(),
                     constVerb,
                     constVerb.GetVerbState()
                  );
                  verb.SetSource(constVerb.GetLHS());

                  if (not ExecuteVerb(context, verb, silent)) {
                     if (silent)
                        throw Exception(Flow, "Recipe AND failure");
                     else
                        LANGULUS_OOPS(Flow, "Recipe AND failure: ");
                  }
                  else if (verb.GetOutput())
                     local << Abandon(verb.GetOutput());
               }
            );

            VERBOSE("Executing neat (verbs executed): ", local);
            output.SmartPush(IndexBack, Abandon(local));*/
            TODO();
         },
         [&](Verb const& constVerb) {
            // Execute verbs                                         
            if (skipVerbs)
               return Loop::Break;

            if (constVerb.IsDone()) {
               if (integrate)
                  output.Compose(constVerb.GetOutput());
               return Loop::Continue;
            }

            // Shallow-copy the verb to make it mutable              
            // Also resets its output                                
            auto verb = Verb::Like(constVerb).In(constVerb.GetLHS());
            const bool canDefer = integrate and constVerb.IsMissing();
            if (not Flow::ExecuteVerb(environment, verb, silent or canDefer)) {
               if (canDefer) {
                  output.Compose(constVerb);
                  return Loop::Continue;
               }
               if (silent)
                  throw Exception("Verb AND failure");
               else
                  LglsError("Verb AND failure: ", verb);
            }

            // Make sure the original verb has been marked done, so  
            // that it isn't executed every time.                    
            auto& original = const_cast<Verb&>(constVerb);
            original.SetOutput(verb.GetOutput());
            original.Done();
            output.Compose(Abandon(verb.GetOutput()));
            return Loop::Continue;
         }
      );
   }

   if (not executed and integrate) {
      // If this is reached, then we had non-verb content               
      // Just propagate its contents                                    
      output.Compose(flow);
   }

   LglsVerbose(Verbose, Logger::Green, "AND scope done: ", flow);
   return true;
}

/// Nested OR execution                                                       
bool ExecuteOR(
   Many const& flow, Many const& environment, Many& output,
   const bool integrate, bool& skipVerbs, const bool silent
) {
   LglsAssumeDev(not flow.IsSparse(), "Can't execute sparse flows");
   size_t executed = 0;
   bool localSkipVerbs = false;

   if (flow.IsDeep()) {
      executed = flow.ForEach([&](Many const& block) {
         // Nest if deep                                             
         Many local;
         if (Flow::Execute(block, environment, local, integrate, localSkipVerbs, silent)) {
            executed = true;
            output.Compose(Abandon(local));
         }
      });
   }
   else {
      executed = flow.ForEach(
         [&](Tag const& tag) {
            // Nest if tags, but retain each tag                 
            if (tag.IsMissing()) {
               // Never touch missing stuff, only propagate it       
               output.Compose(tag);
               return;
            }

            Many local;
            bool unusedSkipVerbs = false;
            if (Flow::Execute(tag.GetData(), environment, local, integrate, unusedSkipVerbs, silent)) {
               executed = true;
               output.Compose(Tag::From(tag, Absorb, Abandon(local)));
            }
         },
         [&](Recipe const& recipe) {
            // Nest if recipes, but retain each recipe         
            Many local;
            if (Flow::Execute(recipe.GetDescriptor(), environment, local, integrate, skipVerbs, silent)) {
               executed = true;
               auto solved = Recipe::From(recipe, Absorb, Abandon(local));

               // We can attempt an implicit Verbs::Create to make   
               // the data at compile-time. Allowed only if no       
               // producer was specified.                            
               if (not recipe.GetTarget().GetProducer() /*and not recipe.GetCharge().IsFlowDependent()*/) {
                  Verbs::Create creator {&solved};
                  if (creator.Run()) {
                     output.Compose(Abandon(creator.GetOutput()));
                     return;
                  }
               }
            
               // Otherwise just propagate                           
               output.Compose(Abandon(solved));
            }
         },
         [&](Neat const& neat) {
            (void)neat;

            // Make a shallow copy of the neat, and strip all        
            // verbs from it. Some of them might get reinserted, if  
            // missing, but generally they will be substituted with  
            // the corresponding results                             
            /*Neat local = neat;
            local.template RemoveData<Verb>();

            local.ForEach(
               [&](Verb const& constVerb) noexcept {
                  if (constVerb.IsMissing()) {
                     // Never touch missing stuff, only propagate it 
                     local << constVerb;
                     return;
                  }

                  // Execute all verbs, push their outputs to the    
                  // local shallow-copied recipe                  
                  auto verb = Verb::FromMeta(
                     constVerb.GetVerb(),
                     constVerb.GetRHS(),
                     constVerb,
                     constVerb.GetVerbState()
                  );
                  verb.SetSource(constVerb.GetLHS());

                  if (ExecuteVerb(context, verb, silent))
                     executed = true;
               }
            );

            output.SmartPush(IndexBack, Abandon(local));*/
            TODO();
         },
         [&](Verb const& constVerb) {
            // Execute verbs                                            
            if (localSkipVerbs)
               return Loop::Break;

            // Shallow-copy the verb to make it mutable                 
            // Also resets its output                                   
            auto verb = Verb::Like(constVerb).In(constVerb.GetLHS());
            const bool canDefer = integrate and constVerb.IsMissing();
            if (not Flow::ExecuteVerb(environment, verb, silent or canDefer)) {
               if (canDefer)
                  output.Compose(constVerb);
               return Loop::Continue;
            }

            executed = true;
            output.Compose(Abandon(verb.GetOutput()));
            return Loop::Continue;
         }
      );
   }

   skipVerbs |= localSkipVerbs;

   if (not executed and integrate) {
      // If this is reached, then we have non-verb flat content         
      // Just propagate it                                              
      output.Compose(flow);
      ++executed;
   }

   if (executed)
      LglsVerbose(Verbose, Logger::Green, "OR scope done: ",   flow);
   else
      LglsVerbose(Verbose, Logger::Red,   "OR scope failed: ", flow);
   return executed;
}
}

/// Nested AND/OR flow execution                                              
///   @param flow the flow to execute                                         
///   @param environment the environment in which scope will be executed.     
///      Note: each verb in the flow can have its own context, but the        
///      environment is the overarching context, which is used to disambiguate
///      and link missing points inside the flow.                             
///   @param output [out] verb execution results and propagated data will be  
///      pushed here                                                          
///   @param integrate execution happens in two stages:                       
///      1. integration: everything not executed will still be pushed to      
///         output, preserving the hierarchy. Useful when integrating verbs.  
///      2. execution: only unexecuted verbs will push to output, especially  
///         useful for collecting side-effects when updating.                 
///   @param skipVerbs [in/out] whether to skip executing verbs in other      
///      branches after an OR-success of a short-circuited verb.              
///   @param silent whether or not to silence logging, in case we're          
///      executing at compile-time, for example.                              
///   @return true of no errors occured                                       
bool Flow::Execute(
   Many const& flow, Many const& environment, Many& output,
   const bool integrate, bool& skipVerbs, const bool silent
) {
   auto results = Many::CopyStates(flow);
   if (flow) {
      if (flow.IsSparse() or flow.IsMissing()) {
         // Forward sparse contents and missing filters without executing them.
         if (integrate) {
            results.Compose(flow);
            LglsVerbose(Verbose, Logger::Green, "AND scope forwarded: {", flow, "}");
         }
      }
      else {
         // Dense flows will be integrated and/or executed              
         LglsVerboseSection(Verbose, "Executing scope");
         if (integrate)
            LglsVerboseAppend(" (integrating): {", flow, '}');
         else
            LglsVerboseAppend(": {", flow, '}');
         
         try {
            if (flow.IsOr())
               ExecuteOR(flow, environment, results, integrate, skipVerbs, silent);
            else
               ExecuteAND(flow, environment, results, integrate, skipVerbs, silent);
         }
         catch (...) {
            // Execution failed                                         
            return false;
         }
      }
   }

   output.Compose(Abandon(results));
   return true;
}

namespace {
   bool InspectVerbContext(Many const& context, bool& allSatisfied) {
      bool found = false;
      if (context.Is<Verb>()) {
         context.ForEach([&](Verb const& nested) {
            found = true;
            allSatisfied &= nested.IsDone()
                         and (nested.GetOutput() or nested.GetOutput().IsMissing());
         });
      }
      else if (context.IsDeep()) {
         context.ForEach([&](Many const& nested) {
            found |= InspectVerbContext(nested, allSatisfied);
         });
      }
      return found;
   }
}

/// Integrate all parts of a verb inside this environment                     
///   @param context [in/out] the context for integration                     
///   @param verb [in/out] verb to integrate                                  
///   @param silent whether or not to silence logging, in case we're          
///      executing at compile-time, for example                               
///   @return true of no errors occured                                       
bool Flow::IntegrateVerb(Many const& environment, Verb& verb, const bool silent) {
   // Integrate the verb source to environment                          
   Many localSource;
   bool sourceSatisfied = true;
   const bool sourceContainsVerb = InspectVerbContext(verb.GetLHS(), sourceSatisfied);
   if (not verb.GetLHS().Is<Redundant>()) {
      bool unusedSkipVerbs = false;
      if (not Flow::Execute(verb.GetLHS(), environment, localSource, true, unusedSkipVerbs, silent)) {
         if (not silent)
            Logger::Error("Error at source of: ", verb);
         return false;
      }
   }
   else localSource = verb.GetLHS().As<Redundant>().mContent;

   sourceSatisfied = true;
   InspectVerbContext(verb.GetLHS(), sourceSatisfied);
   if (not sourceSatisfied) {
      if (not silent)
         Logger::Error("Unsatisfied or outputless verb in execution context: ", verb);
      return false;
   }

   if (not localSource.IsValid()) {
      if (sourceContainsVerb) {
         if (not silent)
            Logger::Error("Verb in execution context produced no output: ", verb);
         return false;
      }
      bool satisfied = true;
      if (InspectVerbContext(environment, satisfied)) {
         if (not satisfied) {
            if (not silent)
               Logger::Error("Unsatisfied verb in execution context: ", verb);
            return false;
         }
         bool unusedSkipVerbs = false;
         if (not Flow::Execute(environment, {}, localSource, true, unusedSkipVerbs, silent))
            return false;
      }
      else localSource = environment;
   }

   bool satisfied = true;
   if (InspectVerbContext(localSource, satisfied)) {
      if (not silent)
         Logger::Error("Unresolved verb in execution context: ", verb);
      return false;
   }

   // Integrate the verb argument to the source                         
   const Many flow = verb.GetRHS();
   Many localArgument;
   bool unusedSkipVerbs = false;
   if (not Flow::Execute(flow, localSource, localArgument, true, unusedSkipVerbs, silent)) {
      if (not silent)
         Logger::Error("Error at argument of: ", verb);
      return false;
   }

   verb.SetArgument(Abandon(localArgument));
   // LOCAL (not upstream): the previous context may be type-constrained, and
   // In() assigns over it, which asserts when the integrated source has a
   // different type. The integrated source replaces the context entirely.
   verb.GetLHS().Reset();
   verb.In(Abandon(localSource));
   return true;
}

/// Execute a single verb, and all subverbs in it, if any.                    
/// Ideally, this function is the last thing that gets called, after          
/// dispatching in all nested context, and after executing all nested branches
/// of a flow. Verb context should be a single flat element.                  
///   @param context [in/out] the context in which verb will be executed      
///   @param verb [in/out] verb to execute                                    
///   @param silent whether or not to silence logging, in case we're          
///      executing at compile-time, for example                               
///   @return true of no errors occured                                       
/// LOCAL (not upstream): RTTI::Block::GetResolved asks the *sparse* type for
/// its resolver, but the resolver is only reflected on the dense type, so
/// abstract pointers (e.g. Module*) never resolve. Resolve on the dense type.
/*static RTTI::Block ResolveDense(RTTI::Block block) {
   auto dense = block.GetDense();
   const auto resolver = dense.type.GetResolver();
   return resolver ? resolver(dense.data) : dense;
}*/

static bool SelectContiguousComponent(RTTI::Block const& context, Verb& verb) {
   const auto rhs = verb.GetRHS();
   if (not context.data or context.type.IsSparse() or verb.GetMass() < 0 or rhs.GetCount() != 1
   or not rhs.Is<TMeta>() or rhs.IsSparse())
      return false;

   const auto tag = rhs.As<TMeta>();
   if (not tag)
      return false;

   const auto& members = context.type.GetMembers();
   for (size_t i = 0; i < members.size(); ++i) {
      const auto& member = members[i];
      if (not member.contiguousGroup or member.extent != 1)
         return false;
      if (not member.tags.contains(tag.GetDefinition()))
         continue;

      const DMeta element {member.contiguousType()};
      if (not DMeta {member.type()}.IsSame(element)
      or not context.type.CastsTo(element, members.size(), true))
         return false;

      // Use the proven component layout, not a member callback that may
      // expect a base-subobject address.
      const Many value {Absorb, RTTI::Block {
         static_cast<unsigned char*>(context.data) + i * element.GetSize(), element, 1
      }};
      verb << Many {Clone(value)};
      return verb.IsDone();
   }
   return false;
}

/// LOCAL (not upstream): body of ExecuteVerb for a context with exactly one
/// flat element. Split out so that DispatchVerb can reuse it per element.
static bool ExecuteVerbFlat(Verb& verb, const bool silent) {
   LglsVerboseSection(Verbose, "Executing verb: ", Logger::Cyan, verb,
      " (a.k.a. ", verb.GetVerb().GetPositiveName(), ')');
   LglsAssumeDev(verb.GetLHS().GetCount() == 1,
      "At this point, verb should contain exactly one LHS item");
   LglsAssert(not verb.GetLHS().IsDeep(),
      "At this point, verb should contain nothing deep in LHS");

   // Execute the verb for the context's content.                       
   // LOCAL (not upstream): resolve abstract pointers (e.g. Module*) to the
   // concrete type, otherwise abilities are searched on the abstract base.
   const auto resolvedLHS = verb.GetLHS().GetResolved();
   //const auto LHST = resolvedLHS.type.GetOrigin();
   auto& abilities = resolvedLHS.type.GetVerbs();
   auto found_verb = abilities.find(verb.GetVerb().GetDefinition());
   if (found_verb != abilities.end() and found_verb->second.binary) {
      if (not found_verb->second.binary(resolvedLHS.data, verb)) {
         if (not silent) {
            Logger::Error("Error executing verb: ", verb, 
               " (a.k.a. ", verb.GetVerb().GetPositiveName(), ')');
         }
         return false;
      }
   }
   else if (not verb.IsVerb<Verbs::Select>() or not SelectContiguousComponent(resolvedLHS, verb)) {
      if (not silent) {
         Logger::Error("No ability to ", Logger::PushYellow, 
            verb.GetVerb().GetPositiveName(), Logger::Pop,
            " found for ", Logger::PushYellow, resolvedLHS.type
         );
      }
      return false;
   }

   LglsVerbose(Verbose, "Executed (on context's contents): ", Logger::Green, verb,
      " (a.k.a. ", verb.GetVerb().GetPositiveName(), ')');
   return true;
}

/// LOCAL (not upstream): wip asserts in ExecuteVerb when the integrated context
/// is not a single flat element (e.g. an OR list of producer modules), and the
/// per-element fallback in the Many dispatcher is never reached. Dispatch the
/// verb over the elements here: OR stops at the first success, AND needs all.
static bool DispatchVerb(Many const& context, Verb& verb, const bool silent) {
   const bool isOr = context.IsOr();
   size_t total = 0, succeeded = 0;
   if (context.IsDeep()) {
      context.ForEach([&](Many const& sub) {
         ++total;
         if (DispatchVerb(sub, verb, silent)) {
            ++succeeded;
            if (isOr)
               return Loop::Break;
         }
         return Loop::Continue;
      });
   }
   else for (auto handle : context) {
      ++total;
      auto local = Verb::Like(verb);
      local.GetLHS().Reset();
      // Refer (not Absorb): the context is const and keeps its references;
      // absorbing would drop one reference per dispatch when the temporary
      // dies, until the producer's allocation reads as disused.
      local.In(Many {Refer(handle)});
      if (context.IsPast())
         local.GetLHS().EnablePast();
      if (context.IsFuture())
         local.GetLHS().EnableFuture();
      if (ExecuteVerbFlat(local, silent)) {
         verb << Abandon(local.GetOutput());
         ++succeeded;
         if (isOr)
            break;
      }
   }
   return isOr ? succeeded > 0 : (total > 0 and succeeded == total);
}

bool Flow::ExecuteVerb(Many const& environment, Verb& verb, const bool silent) {
   LglsAssumeDev(not verb.IsDone(),
      "Shouldn't be called for verbs that are satisfied");
      
   // Integration (and execution of subverbs if any).                   
   // Source and argument will be executed locally if scripts, and      
   // substituted with their results in the verb.                       
   if (not Flow::IntegrateVerb(environment, verb, silent)) {
      if (not silent) {
         Logger::Error("Error integrating verb: ", verb, " (a.k.a. ", verb.GetVerb().GetPositiveName(), ')');
      }
      return false;
   }

   if (verb.IsVerb<Verbs::Do>()) {
      if (verb.IsMissing()) {
         if (not silent)
            Logger::Error("Do requires resolved operands: ", verb);
         return false;
      }

      // A Do verb is done at this point, because the subverbs          
      // inside (if any) should be done in the integration phase. This  
      // also acts as regression protection. All we need to make sure   
      // is that the integrated argument (or source) are propagated to  
      // the verb's output.                                             
      if (not verb.GetOutput()) {
         if (verb)   verb << verb.GetRHS();
         else        verb << verb.GetLHS();
      }

      return true;
   }

   return Inner::DispatchIntegratedVerb(verb, silent);
}

bool Flow::Inner::DispatchIntegratedVerb(Verb& verb, const bool silent) {
   // Container abilities such as conjunction operate on the whole sequence,
   // not on each element followed by a separate copy of the right operand.
   const auto& abilities = MetaDataOf<Many>().GetVerbs();
   auto ability = abilities.find(verb.GetVerb().GetDefinition());
   if (ability != abilities.end() and ability->second.binary
   and ability->second.binary(&verb.GetLHS(), verb))
      return true;

   if (not verb.GetLHS())
      return verb.Run(silent);

   // LOCAL (not upstream): dispatch over non-flat contexts
   if (verb.GetLHS().GetCount() != 1 or verb.GetLHS().IsDeep()) {
      const Many context = verb.GetLHS();
      if (not DispatchVerb(context, verb, silent))
         return false;
      verb.Done();
      return true;
   }
   return ExecuteVerbFlat(verb, silent);

}