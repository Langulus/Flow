///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2014 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#pragma once
#include <Langulus/TVerb.hpp>
#include <Langulus/CT/Able.hpp>
#include <Langulus/CT/Number.hpp>
#include <Langulus/Annies/Functional/ForEach.hpp>
#include <Langulus/Annies/Functional/Insert.hpp>
#include <cmath>
#include <limits>
#include <type_traits>
#include <utility>


LANGULUS_DEFINE_OPERATOR(Multiply, Divide, "*", " / ", 5,
   "Performs arithmetic multiplication or division.",
   signed char, unsigned char, short, unsigned short, int, unsigned int,
   long, unsigned long, long long, unsigned long long, float, double, long double
);

namespace Langulus::CTTI
{
   template<class T>
   concept BuiltinMultipliable = CT::BuiltinNumberUnambiguously<T>
      and not CT::Character<T>;

   LglsImplementAbilitiesForConcept(BuiltinMultipliable, LHS) {
      using Can = Verbs::Multiply;

      template<class RHS>
      static bool ConvertNumber(RHS value, LHS& result) {
         // The result retains the left operand's type, as in Math's ability.
         if constexpr (::std::is_integral_v<LHS>) {
            if constexpr (::std::is_integral_v<RHS>) {
               if (not ::std::in_range<LHS>(value))
                  return false;
            }
            else {
               const long double converted = static_cast<long double>(value);
               const long double limit = ::std::ldexp(1.0L, ::std::numeric_limits<LHS>::digits);
               const long double lower = ::std::is_signed_v<LHS> ? -limit : 0;
               if (not ::std::isfinite(converted) or converted < lower or converted >= limit)
                  return false;
            }
         }
         result = static_cast<LHS>(value);
         return true;
      }

      static bool Multiply(LHS& lhs, LHS rhs) {
         if constexpr (::std::is_integral_v<LHS> and ::std::is_signed_v<LHS>) {
            const auto min = ::std::numeric_limits<LHS>::min();
            const auto max = ::std::numeric_limits<LHS>::max();
            if (lhs > 0) {
               if ((rhs > 0 and lhs > max / rhs)
               or (rhs < 0 and rhs < min / lhs))
                  return false;
            }
            else if (lhs < 0) {
               if ((rhs > 0 and lhs < min / rhs)
               or (rhs < 0 and lhs < max / rhs))
                  return false;
            }
            lhs = static_cast<LHS>(lhs * rhs);
         }
         else if constexpr (::std::is_integral_v<LHS>)
            lhs = static_cast<LHS>(static_cast<::std::uintmax_t>(lhs) * static_cast<::std::uintmax_t>(rhs));
         else lhs *= rhs;
         return true;
      }

      static bool Default(LHS const& lhs, CT::Executable auto& verb) {
         Many const rhs = verb.GetRHS();
         if (verb.GetLHS().IsMissing() or rhs.IsMissing()
         or rhs.IsEmpty() or rhs.IsSparse() or rhs.IsDeep())
            return false;

         const auto mass = verb.GetMass();
         LHS magnitude;
         if (not ConvertNumber(mass < 0 ? -mass : mass, magnitude))
            return false;

         LHS result = lhs;
         bool matched = false;
         bool success = true;
         ForEach(Types<
            signed char, unsigned char, short, unsigned short, int, unsigned int,
            long, unsigned long, long long, unsigned long long, float, double, long double
         > {}, [&]<class RHS> {
            if (not rhs.template IsSame<RHS>())
               return;
            matched = true;
            rhs.ForEach([&](RHS item) {
               LHS factor;
               if (not ConvertNumber(item, factor) or not Multiply(factor, magnitude)) {
                  success = false;
                  return Loop::Break;
               }
               if (mass < 0) {
                  if (factor == 0) {
                     success = false;
                     return Loop::Break;
                  }
                  if constexpr (::std::is_integral_v<LHS> and ::std::is_signed_v<LHS>) {
                     if (result == ::std::numeric_limits<LHS>::min() and factor == -1) {
                        success = false;
                        return Loop::Break;
                     }
                  }
                  result = static_cast<LHS>(result / factor);
               }
               else if (not Multiply(result, factor)) {
                  success = false;
                  return Loop::Break;
               }
               return Loop::Continue;
            });
         });
         if (not matched or not success)
            return false;
         verb << result;
         return true;
      }
   };
}
