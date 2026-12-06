///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include <Langulus/Flow/Missing.hpp>
#include <Langulus/Flow/Entangled.hpp>
#include <Langulus/Temporal.hpp>

#include <Langulus/Annies/Functional/ForEach.hpp>
#include <Langulus/Annies/Functional/Compare.hpp>
#include <Langulus/Annies/Functional/Remove.hpp>

using namespace Langulus::Flow;

namespace
{
   constexpr int CarryOverLimit = 100;
}

/// Serialize temporal as Code                                                
Temporal::operator Code() const {
   return Text::Mention(this);
}

/// Serialize temporal as debug string                                        
Temporal::operator Text() const {
   return Text::Mention(this);
}

/// Dump the contents of the flow to the log in a pretty, colorized and       
/// easily readable way                                                       
void Temporal::Dump() const {
   Logger::Verbose(*this, Logger::PushPurple, ": DUMPING CONTENTS...");

   if (mPriorityStack) {
      auto tab = Logger::Section(Logger::PushPurple, "At start:");
      bool first = true;
      DumpInner(mPriorityStack, true, first);
   }

   for (auto pair : mTimeStack) {
      auto tab = Logger::Section(Logger::PushPurple, "At time ", pair.GetKey(), ":");
      pair.GetVal()->Dump();
   }

   for (auto pair : mFrequencyStack) {
      auto tab = Logger::Section(Logger::PushPurple, "At rate ", pair.GetKey(), ":");
      pair.GetVal()->Dump();
   }
}

/// Dump a separator, that depends on AND/OR data container, newline, and     
/// whether it's the first element                                            
void Temporal::DumpSeparator(Many const& data, bool newline, bool& first) {
   if (not first) {
      if (data.IsOr()) {
         if (newline)
            Logger::Verbose(Logger::PushDarkYellow, "or ", Logger::Pop);
         else
            Logger::Append(Logger::PushDarkYellow, " or ", Logger::Pop);
      }
      else {
         Logger::Append(", ");

         if (newline)
            Logger::Verbose("");
      }
   }
   else if (newline) {
      if (data.IsOr())
         Logger::Verbose("   ");
      else
         Logger::Verbose("");
   }

   first = false;
}

/// Inner nested dumper                                                       
///   @return true if stuff was dumped on a new line                          
bool Temporal::DumpInner(Many const& data, bool newline, bool& first) {
   if (data.IsEmpty())
      return false;

   Text serial;
   Langulus::Serialize(data, serial);
   const bool tooLong = serial.GetCount() > CarryOverLimit;

   if (data.IsDeep()) {
      // Nest                                                           
      data.ForEach([&](Many const& group) {
         if (group.IsOr()) {
            DumpSeparator(data, newline or tooLong, first);
            Logger::Append(Logger::PushDarkYellow, '(', Logger::Pop);
            if (tooLong)
               Logger::Append(Logger::Tab);

            bool inner = true;
            group.Apply([&](auto const& subgroup) {
               DumpSeparator(group, tooLong, inner);
               bool unused = true;
               DumpInner(subgroup, false, unused);
            });

            if (tooLong) {
               Logger::Append(Logger::Untab);
               Logger::Verbose(Logger::PushDarkYellow, ')', Logger::Pop);
            }
            else Logger::Append(Logger::PushDarkYellow, ')', Logger::Pop);
         }
         else DumpInner(group, newline or tooLong, first);
      });

      return tooLong;
   }

   // Flat if reached                                                   
   // Do some special formatting for specific things                    
   const auto done = data.ForEach(
      [&](Verb const& v) {
         DumpSeparator(data, newline or tooLong, first);
         DumpVerb(v);
      },
      [&](Recipe const& r) {
         DumpSeparator(data, newline or tooLong, first);
         DumpRecipe(r);
      },
      [&](Tag const& t) {
         DumpSeparator(data, newline or tooLong, first);
         DumpTag(t);
      },
      [&](MissingFuture const& p) {
         if (p.mSuspended) {
            if (p.mContent) {
               bool unused = true;
               DumpSeparator(data, newline or tooLong, first);
               DumpInner(p.mContent, false, unused);
            }
            return;
         }

         // Write a missing future linking point                        
         DumpSeparator(data, newline or tooLong, first);

         if (p.mContent) {
            bool unused = true;
            DumpInner(p.mContent, false, unused);
            DumpSeparator(data, newline or tooLong, first);
         }

         DumpMissing(p);
      },
      [&](MissingPast const& p) {
         // Write a missing past linking point                          
         DumpSeparator(data, newline or tooLong, first);

         if (p.mContent) {
            bool unused = true;
            DumpInner(p.mContent, false, unused);
            DumpSeparator(data, newline or tooLong, first);
         }

         DumpMissing(p);
      },
      [&](RTTI::Inner::Definition const* meta) {
         // Write meta definition                                       
         DumpSeparator(data, newline or tooLong, first);

         auto dmeta = RTTI::DMeta {meta};
         if (dmeta) {
            Logger::Append(dmeta);
            return;
         }

         auto tmeta = RTTI::TMeta {meta};
         if (tmeta) {
            Logger::Append(Logger::PushPurple, tmeta, Logger::Pop);
            return;
         }

         auto cmeta = RTTI::CMeta {meta};
         if (cmeta) {
            Logger::Append(Logger::PushYellow, cmeta, Logger::Pop);
            return;
         }

         auto vmeta = RTTI::VMeta {meta};
         if (vmeta) {
            Logger::Append(Logger::PushBlue, vmeta, Logger::Pop);
            return;
         }
      },
      [&](Code const& p) {
         // Write code                                                  
         DumpSeparator(data, newline or tooLong, first);
         Logger::Append(Logger::PushDarkCyan, Logger::Invert, '{', p, '}', Logger::Pop);
      },
      [&](Text const& p) {
         // Write text literal                                          
         DumpSeparator(data, newline or tooLong, first);
         Logger::Append(Logger::PushRed, '`', p, '`', Logger::Pop);
      }
   );

   // Just dump anything else                                           
   if (not done) {
      if (data.IsMissing()) {
         DumpSeparator(data, newline or tooLong, first);

         if (data.IsPast())
            Logger::Append(Logger::PushYellow, data, Logger::Pop);
         else
            Logger::Append(Logger::PushGreen, data, Logger::Pop);
      }
      else {
         data.Apply([&](auto const& element) {
            DumpSeparator(data, newline or tooLong, first);
            Logger::Append(element);
         });
      }
   }

   return tooLong;
}

/// Dump a missing point as a hexxed address                                  
void Temporal::DumpMissing(Missing const& p) {
   const auto color = p.mFilter.IsPast() ? Logger::PushDarkYellow : Logger::PushDarkGreen;

   if (p.mPriority) {
      Logger::Append(color, Logger::Invert, '(', Logger::Hex(&p), ' ', p.mFilter);
      if (p.mPriority)
         Logger::Append(" !", p.mPriority);
      Logger::Append(')', Logger::Pop);
   }
   else Logger::Append(color, Logger::Invert, '(', Logger::Hex(&p), ' ', p.mFilter, ')', Logger::Pop);
}

/// Dump a verb                                                               
void Temporal::DumpVerb(Verb const& v) {
   if (v.IsDone() and v.GetOutput()) {
      // If verb has been executed with output, just dump the           
      // output                                                         
      bool unused = true;
      DumpInner(v.GetOutput(), false, unused);
      return;
   }

   // Can we fit the verb on a single line?                             
   Text serv;
   Langulus::Serialize(v, serv);
   const auto separated = serv.GetCount() > CarryOverLimit;

   // If reached, then verb hasn't been executed yet                    
   // Let's check if there's a source in which verb will be executed in 
   using Rules = CTTI::Serializer<Annies::Text>;
   if (v.GetLHS().IsValid()) {
      Text srcScope;
      if (Rules::BeginScope(v.GetLHS(), srcScope))
         Logger::Append(Logger::PushBlue, srcScope, Logger::Pop);
      else if (separated)
         Logger::Append(Logger::PushBlue, '(', Logger::Pop, Logger::Tab);

      bool unused = true;
      DumpInner(v.GetLHS(), separated, unused);

      srcScope.Clear();
      if (Rules::EndScope(v.GetLHS(), srcScope))
         Logger::Append(Logger::PushBlue, srcScope, Logger::Pop);
      else if (separated) {
         Logger::Append(Logger::Untab);
         Logger::Verbose(Logger::PushBlue, ')', Logger::Pop);
      }
   }

   // After the source, we decide whether to write verb token or        
   // verb operator, depending on verb definition, state, and charge    
   bool writtenAsToken = false;
   const auto token = v.GetOperatorToken(writtenAsToken);
   if (writtenAsToken and v.GetLHS().IsValid())
      Logger::Append(' ');

   Logger::Append(Logger::PushBlue, token, Logger::Pop);

   const auto arg = v.GetRHS();
   if (not arg.IsValid())
      return;

   if (writtenAsToken and arg.IsValid())
      Logger::Append(' ');

   Text argScope;
   if (Rules::BeginScope(arg, argScope))
      Logger::Append(Logger::PushBlue, argScope, Logger::Pop);
   else if (separated)
      Logger::Append(Logger::PushBlue, '(', Logger::Pop, Logger::Tab);

   bool unused = true;
   DumpInner(arg, separated, unused);

   argScope.Clear();
   if (Rules::EndScope(arg, argScope))
      Logger::Append(Logger::PushBlue, argScope, Logger::Pop);
   else if (separated) {
      Logger::Append(Logger::Untab);
      Logger::Verbose(Logger::PushBlue, ')', Logger::Pop);
   }
}

/// Dump a recipe                                                             
void Temporal::DumpRecipe(Recipe const& recipe) {
   // Can we fit the recipe on a single line?                           
   Text serv;
   Langulus::Serialize(recipe, serv);
   const auto separated = serv.GetCount() > CarryOverLimit;

   // Write the type, charge, and open the scope                        
   Logger::Append(recipe.GetTarget(), recipe.GetCharge(), '(');
   if (separated)
      Logger::Append(Logger::Tab);

   // Write the descriptor contents                                     
   bool unused = true;
   DumpInner(recipe.GetDescriptor(), separated, unused);

   // Close the scope                                                   
   if (separated) {
      Logger::Append(Logger::Untab);
      Logger::Verbose(')');
   }
   else Logger::Append(')');
}

/// Dump a tag                                                                
void Temporal::DumpTag(Tag const& t) {
   // Can we fit the tag on a single line?                              
   Text serv;
   Langulus::Serialize(t, serv);
   const auto separated = serv.GetCount() > CarryOverLimit;

   // Write the tag and open the scope                                  
   Logger::Append(Logger::PushPurple, t.GetTag(), '(', Logger::Pop);
   if (separated)
      Logger::Append(Logger::Tab);

   // Write the tag contents                                            
   bool unused = true;
   DumpInner(t.GetData(), separated, unused);

   // Close the scope                                                   
   if (separated) {
      Logger::Append(Logger::Untab);
      Logger::Verbose(Logger::PushPurple, ')', Logger::Pop);
   }
   else Logger::Append(Logger::PushPurple, ')', Logger::Pop);
}
