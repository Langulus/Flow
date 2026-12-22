///                                                                           
/// Langulus::Flow                                                            
/// Copyright (c) 2017 Dimo Markov <team@langulus.com>                        
/// Part of the Langulus framework, see https://langulus.com                  
///                                                                           
/// SPDX-License-Identifier: GPL-3.0-or-later                                 
///                                                                           
#include "Common.hpp"
#include <Langulus/TRef.hpp>
#include <Langulus/Flow/Export.hpp>
#include <Langulus/Verbs/Create.hpp>
#include <Langulus/Verbs/Interpret.hpp>


SCENARIO("Test factories on the stack") {
   static MemoryState memoryState;

   Producer producer;

   GIVEN("A factory with default usage") {
      TFactory<Producible> factory;

      REQUIRE(factory.IsUnique == false);
      //REQUIRE(factory.GetReusable() == nullptr);//TODO test these in TSlots in Annies
      //REQUIRE(not factory.GetHashmap());
      REQUIRE(factory.IsEmpty());
      REQUIRE(factory.GetType() == MetaOf<Producible>());

      WHEN("Two default elements produced") {
         const auto descriptor = Recipe::For<Producible>();
         Verbs::Create creator {descriptor};
         const Producible prototype {&producer, Neat {descriptor.GetDescriptor()}};
         Many const normalized {};
         //const auto hash = normalized.GetHash();

         factory.Create(&producer, creator);
         auto out1 = creator.GetOutput();
         REQUIRE(creator.IsDone());
         REQUIRE(out1.GetCount() == 1);
         REQUIRE(out1.IsExact<Producible*>());

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in creator.mOutput											
         REQUIRE(out1.As<Producible*>()->GetReferences() == 4);

         creator.Clear();

         factory.Create(&producer, creator);
         REQUIRE(creator.IsDone());
         auto out2 = creator.GetOutput();
         REQUIRE(out2.GetCount() == 1);
         REQUIRE(out2.IsExact<Producible*>());

         // creator.mOutput now contains the new element                
         REQUIRE(out1.As<Producible*>()->GetReferences() == 3);

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out2														
         //       once in creator.mOutput											
         REQUIRE(out2.As<Producible*>()->GetReferences() == 4);
         REQUIRE(out1.As<Producible*>() != out2.As<Producible*>());

         //REQUIRE(factory.GetReusable() == factory.GetFrames()[0].GetRaw() + 2);
         //REQUIRE(factory.GetHashmap().GetCount() == 1);
         REQUIRE(factory.GetCount() == 2);
         REQUIRE(factory.GetType() == MetaOf<Producible>());

         /*REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData == prototype);
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetHash() == hash);
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == normalized);
         // Kept once in TFactory, once in out1                         
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetReferences() == 2);

         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData == prototype);
         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData.GetHash() == hash);
         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData.GetDescriptor() == normalized);
         // Kept once in TFactory, once in out1, once in creator.mOutput
         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData.GetReferences() == 3);

         REQUIRE(factory.GetHashmap()[hash].GetCount() == 2);
         REQUIRE(factory.GetHashmap()[hash][0] == &factory.GetFrames()[0].GetRaw()[0]);
         REQUIRE(factory.GetHashmap()[hash][1] == &factory.GetFrames()[0].GetRaw()[1]);*/

         const_cast<Producible&>(prototype).Reference(-1);
      }
   }

   GIVEN("A factory with unique usage") {
      // The factory can retain a pointer into this storage until teardown.
      TMany<Producer> context;
      TFactoryUnique<Producible> factory;

      REQUIRE(factory.IsUnique == true);
      //REQUIRE(factory.GetReusable() == nullptr);
      //REQUIRE(not factory.GetHashmap());
      REQUIRE(factory.IsEmpty());
      REQUIRE(factory.GetType() == MetaOf<Producible>());

      WHEN("Two default elements produced") {
         const auto descriptor = Recipe::For<Producible>();
         Verbs::Create creator {descriptor};
         const Producible prototype {&producer, Neat {descriptor.GetDescriptor()}};

         factory.Create(&producer, creator);
         auto out1 = creator.GetOutput();

         creator.Clear();

         factory.Create(&producer, creator);
         auto out2 = creator.GetOutput();

         Many const normalized {};
         //const auto hash = normalized.GetHash();

         REQUIRE(creator.IsDone());
         REQUIRE(out1.GetCount() == 1);
         REQUIRE(out1.IsExact<Producible*>());

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in out2														
         //       once in creator.mOutput											
         REQUIRE(out1.As<Producible*>()->GetReferences() == 5);
         REQUIRE(out1.IsSparse());
         REQUIRE(out1 == out2);

         /*REQUIRE(factory.GetReusable() == factory.GetFrames()[0].GetRaw() + 1);
         REQUIRE(factory.GetHashmap().GetCount() == 1);*/
         REQUIRE(factory.GetCount() == 1);
         REQUIRE(factory.GetType() == MetaOf<Producible>());
         /*REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData == prototype);
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetHash() == hash);
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == normalized);
         REQUIRE(factory.GetHashmap()[hash].GetCount() == 1);
         REQUIRE(factory.GetHashmap()[hash][0] == &factory.GetFrames()[0].GetRaw()[0]);*/

         const_cast<Producible&>(prototype).Reference(-1);
      }
      
      WHEN("Two elements produced via descriptors, with parent on the heap") {
         context.InsertDefault();

         const auto descriptor = Recipe::For<Producible>(
            Tags::Parent(&context[0]), "test"
         );
         Verbs::Create creator {&descriptor};
         const Producible prototype {&producer, Neat {descriptor.GetDescriptor()}};

         factory.Create(&producer, creator);
         auto out1 = creator.GetOutput();

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in creator.mOutput											
         REQUIRE(out1.As<Producible*>()->GetReferences() == 4);

         creator.Clear();

         factory.Create(&producer, creator);
         auto out2 = creator.GetOutput();

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in out2														
         //       once in creator.mOutput											
         REQUIRE(out2.As<Producible*>()->GetReferences() == 5);

         //TODO Missing stuff shouldn't participate in hashing
         //const auto hash = descriptor.GetDescriptor().GetHash();

         #if LANGULUS_FEATURE(MANAGED_MEMORY)
            REQUIRE(context.GetUses() == 4);
         #else
            REQUIRE(context.GetUses() == 1);
         #endif
         REQUIRE(context[0].GetReferences() == 4);
         REQUIRE(creator.IsDone());
         REQUIRE(out1.GetCount() == 1);
         REQUIRE(out1.IsExact<Producible*>());
         REQUIRE(out1.IsSparse());
         REQUIRE(out1 == out2);

         /*REQUIRE(factory.GetReusable() == factory.GetFrames()[0].GetRaw() + 1);
         REQUIRE(factory.GetHashmap().GetCount() == 1);*/
         REQUIRE(factory.GetCount() == 1);
         REQUIRE(factory.GetType() == MetaOf<Producible>());
         /*REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData == prototype);
         //TODO Missing stuff shouldn't participate in comparison
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetHash() == hash);
         REQUIRE(factory.GetHashmap()[hash].GetCount() == 1);
         REQUIRE(factory.GetHashmap()[hash][0] == &factory.GetFrames()[0].GetRaw()[0]);*/

         const_cast<Producible&>(prototype).Reference(-1);
      }

      WHEN("Two elements produced via descriptors, with parent on the stack") {
         const auto descriptor = Recipe::For<Producible>(
            Tags::Parent(&producer), "test"
         );
         Verbs::Create creator {&descriptor};
         const Producible prototype {&producer, Neat {descriptor.GetDescriptor()}};

         factory.Create(&producer, creator);
         auto out1 = creator.GetOutput();

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in creator.mOutput											
         REQUIRE(out1.As<Producible*>()->GetReferences() == 4);

         creator.Clear();

         factory.Create(&producer, creator);
         auto out2 = creator.GetOutput();

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in out2														
         //       once in creator.mOutput											
         REQUIRE(out2.As<Producible*>()->GetReferences() == 5);

         //TODO Missing stuff shouldn't participate in hashing
         //const auto hash = descriptor.GetDescriptor().GetHash();

         // Kept: once on creation at start of test                     
         //       once inside Tags::Parent inside descriptor            
         REQUIRE(producer.GetReferences() == 4);
         REQUIRE(creator.IsDone());
         REQUIRE(out1.GetCount() == 1);
         REQUIRE(out1.IsExact<Producible*>());
         REQUIRE(out1.IsSparse());
         REQUIRE(out1 == out2);

         /*REQUIRE(factory.GetReusable() == factory.GetFrames()[0].GetRaw() + 1);
         REQUIRE(factory.GetHashmap().GetCount() == 1);*/
         REQUIRE(factory.GetCount() == 1);
         REQUIRE(factory.GetType() == MetaOf<Producible>());
         /*REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData == prototype);
         //TODO Missing stuff shouldn't participate in comparison
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetHash() == hash);
         REQUIRE(factory.GetHashmap()[hash].GetCount() == 1);
         REQUIRE(factory.GetHashmap()[hash][0] == &factory.GetFrames()[0].GetRaw()[0]);*/

         const_cast<Producible&>(prototype).Reference(-1);
      }
   }

   REQUIRE(memoryState.Assert());
   REQUIRE_FALSE(Allocator::CollectGarbage());
}

SCENARIO("Test factories on the heap") {
   static MemoryState memoryState;

   // The factory can retain a pointer to the stack parent until teardown.
   Producer context;
   TMany<Producer> wrappedProducer;
   wrappedProducer.InsertDefault();
   auto& producer = wrappedProducer[0];

   GIVEN("A factory with default usage") {
      auto& factory = producer.factory1;

      REQUIRE(factory.IsUnique == false);
      /*REQUIRE(factory.GetReusable() == nullptr);
      REQUIRE(not factory.GetHashmap());*/
      REQUIRE(factory.IsEmpty());
      REQUIRE(factory.GetType() == MetaOf<Producible>());

      WHEN("Two default elements produced") {
         const auto descriptor = Recipe::For<Producible>();
         Verbs::Create creator {descriptor};
         const Producible prototype {&producer, Neat {descriptor.GetDescriptor()}};
         Many const normalized {};
         //const auto hash = normalized.GetHash();

         factory.Create(&producer, creator);
         auto out1 = creator.GetOutput();
         REQUIRE(creator.IsDone());
         REQUIRE(out1.GetCount() == 1);
         REQUIRE(out1.IsExact<Producible*>());

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in creator.mOutput											
         REQUIRE(out1.As<Producible*>()->GetReferences() == 4);
         REQUIRE(out1.IsSparse());

         creator.Clear();

         factory.Create(&producer, creator);
         REQUIRE(creator.IsDone());
         auto out2 = creator.GetOutput();
         REQUIRE(out2.GetCount() == 1);
         REQUIRE(out2.IsExact<Producible*>());

         // creator.mOutput new contains the new element                
         REQUIRE(out1.As<Producible*>()->GetReferences() == 3);

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out2														
         //       once in creator.mOutput											
         REQUIRE(out2.As<Producible*>()->GetReferences() == 4);
         REQUIRE(out2.IsSparse());

         /*REQUIRE(factory.GetReusable() == factory.GetFrames()[0].GetRaw() + 2);
         REQUIRE(factory.GetHashmap().GetCount() == 1);*/
         REQUIRE(factory.GetCount() == 2);
         REQUIRE(factory.GetType() == MetaOf<Producible>());

         /*REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData == prototype);
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetHash() == hash);
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == normalized);
         // Kept once in TFactory, once in out1                         
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetReferences() == 2);

         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData == prototype);
         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData.GetHash() == hash);
         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData.GetDescriptor() == normalized);
         // Kept once in TFactory, once in out1, once in creator.mOutput
         REQUIRE(factory.GetFrames()[0].GetRaw()[1].mData.GetReferences() == 3);

         REQUIRE(factory.GetHashmap()[hash].GetCount() == 2);
         REQUIRE(factory.GetHashmap()[hash][0] == &factory.GetFrames()[0].GetRaw()[0]);
         REQUIRE(factory.GetHashmap()[hash][1] == &factory.GetFrames()[0].GetRaw()[1]);*/

         const_cast<Producible&>(prototype).Reference(-1);
      }

      factory.Teardown();
   }

   GIVEN("A factory with unique usage") {
      auto& factory = producer.factory2;

      REQUIRE(factory.IsUnique == true);
      /*REQUIRE(factory.GetReusable() == nullptr);
      REQUIRE(not factory.GetHashmap());*/
      REQUIRE(factory.IsEmpty());
      REQUIRE(factory.GetType() == MetaOf<Producible>());

      WHEN("Two default elements produced") {
         const auto descriptor = Recipe::For<Producible>();
         Verbs::Create creator {descriptor};
         const Producible prototype {&producer, Neat {descriptor.GetDescriptor()}};

         factory.Create(&producer, creator);
         auto out1 = creator.GetOutput();

         creator.Clear();

         factory.Create(&producer, creator);
         auto out2 = creator.GetOutput();

         Many const normalized {};
         //const auto hash = normalized.GetHash();

         REQUIRE(creator.IsDone());
         REQUIRE(out1.GetCount() == 1);
         REQUIRE(out1.IsExact<Producible*>());

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in out2														
         //       once in creator.mOutput											
         REQUIRE(out1.As<Producible*>()->GetReferences() == 5);
         REQUIRE(out1.IsSparse());
         REQUIRE(out1 == out2);

         /*REQUIRE(factory.GetReusable() == factory.GetFrames()[0].GetRaw() + 1);
         REQUIRE(factory.GetHashmap().GetCount() == 1);*/
         REQUIRE(factory.GetCount() == 1);
         REQUIRE(factory.GetType() == MetaOf<Producible>());
         /*REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData == prototype);
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetHash() == hash);
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == normalized);
         REQUIRE(factory.GetHashmap()[hash].GetCount() == 1);
         REQUIRE(factory.GetHashmap()[hash][0] == &factory.GetFrames()[0].GetRaw()[0]);*/

         const_cast<Producible&>(prototype).Reference(-1);
      }
      
      WHEN("Two elements produced via descriptors, with parent on the heap (inducing a circular dependency)") {
         const auto descriptor = Recipe::For<Producible>(
            Tags::Parent(&producer), "test"
         );
         Verbs::Create creator {&descriptor};
         const Producible prototype {&producer, Neat {descriptor.GetDescriptor()}};

         factory.Create(&producer, creator);
         auto out1 = creator.GetOutput();

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in creator.mOutput											
         REQUIRE(out1.As<Producible*>()->GetReferences() == 4);

         creator.Clear();

         factory.Create(&producer, creator);
         auto out2 = creator.GetOutput();

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in out2														
         //       once in creator.mOutput											
         REQUIRE(out2.As<Producible*>()->GetReferences() == 5);

         //TODO Missing stuff shouldn't participate in hashing
         //const auto hash = descriptor.GetDescriptor().GetHash();

         // Kept: once on creation at start of test                     
         //       once inside Tags::Parent inside descriptor            
         REQUIRE(producer.GetReferences() == 4);
         REQUIRE(creator.IsDone());
         REQUIRE(out1.GetCount() == 1);
         REQUIRE(out1.IsExact<Producible*>());
         REQUIRE(out1.IsSparse());
         REQUIRE(out1 == out2);

         /*REQUIRE(factory.GetReusable() == factory.GetFrames()[0].GetRaw() + 1);
         REQUIRE(factory.GetHashmap().GetCount() == 1);*/
         REQUIRE(factory.GetCount() == 1);
         REQUIRE(factory.GetType() == MetaOf<Producible>());
         /*REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData == prototype);
         //TODO Missing stuff shouldn't participate in comparison
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetHash() == hash);
         REQUIRE(factory.GetHashmap()[hash].GetCount() == 1);
         REQUIRE(factory.GetHashmap()[hash][0] == &factory.GetFrames()[0].GetRaw()[0]);*/

         const_cast<Producible&>(prototype).Reference(-1);
      }

      WHEN("Two elements produced via descriptors, with parent on the stack") {
         const auto descriptor = Recipe::For<Producible>(
            Tags::Parent(&context), "test"
         );
         Verbs::Create creator {&descriptor};
         const Producible prototype {&producer, Neat {descriptor.GetDescriptor()}};

         factory.Create(&producer, creator);
         auto out1 = creator.GetOutput();

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in creator.mOutput											
         REQUIRE(out1.As<Producible*>()->GetReferences() == 4);

         creator.Clear();

         factory.Create(&producer, creator);
         auto out2 = creator.GetOutput();

         // Kept: twice in TFactory (THive + mIndexedByDescriptor)		
         //       once in out1														
         //       once in out2														
         //       once in creator.mOutput											
         REQUIRE(out2.As<Producible*>()->GetReferences() == 5);

         //TODO Missing stuff shouldn't participate in hashing
         //const auto hash = descriptor.GetDescriptor().GetHash();

         REQUIRE(context.GetReferences() == 4);
         REQUIRE(creator.IsDone());
         REQUIRE(out1.GetCount() == 1);
         REQUIRE(out1.IsExact<Producible*>());
         REQUIRE(out1.IsSparse());
         REQUIRE(out1 == out2);

         /*REQUIRE(factory.GetReusable() == factory.GetFrames()[0].GetRaw() + 1);
         REQUIRE(factory.GetHashmap().GetCount() == 1);*/
         REQUIRE(factory.GetCount() == 1);
         REQUIRE(factory.GetType() == MetaOf<Producible>());
         /*REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData == prototype);
         //TODO Missing stuff shouldn't participate in comparison
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetDescriptor() == descriptor.GetDescriptor());
         REQUIRE(factory.GetFrames()[0].GetRaw()[0].mData.GetHash() == hash);
         REQUIRE(factory.GetHashmap()[hash].GetCount() == 1);
         REQUIRE(factory.GetHashmap()[hash][0] == &factory.GetFrames()[0].GetRaw()[0]);*/

         const_cast<Producible&>(prototype).Reference(-1);
      }

      factory.Teardown();
   }

   wrappedProducer.Reset();
   REQUIRE(context.GetReferences() == 1);
   context.Reference(-1);

   REQUIRE(memoryState.Assert());
   REQUIRE_FALSE(Allocator::CollectGarbage());
}

SCENARIO("Nested factories and circular referencing") {
   static MemoryState memoryState;

   TMany<DeepProducer> wrappedProducer;
   wrappedProducer.InsertDefault();
   auto& deepProducer = wrappedProducer[0];

   GIVEN("A factory") {
      Verbs::Create creator1 {
         Recipe::For<ShallowProducer>(
            Tags::Parent(&deepProducer)/*, Text {"test"}*/
         )
      };

      deepProducer.factory.Create(&deepProducer, creator1);
      deepProducer.factory.Create(&deepProducer, creator1);
      deepProducer.factory.Create(&deepProducer, creator1);
      deepProducer.factory.Create(&deepProducer, creator1);
      deepProducer.factory.Create(&deepProducer, creator1);
      deepProducer.factory.Create(&deepProducer, creator1);
      deepProducer.factory.Create(&deepProducer, creator1);

      auto& shallowProducer = creator1.GetOutput().As<ShallowProducer>();
      Verbs::Create creator2 {
         Recipe::For<TheProducible>(
            Tags::Parent(&shallowProducer)/*, Text {"test"}*/
         )
      };

      shallowProducer.factory.Create(&shallowProducer, creator2);
      shallowProducer.factory.Create(&shallowProducer, creator2);
      shallowProducer.factory.Create(&shallowProducer, creator2);
      shallowProducer.factory.Create(&shallowProducer, creator2);
      shallowProducer.factory.Create(&shallowProducer, creator2);
      shallowProducer.factory.Create(&shallowProducer, creator2);
      shallowProducer.factory.Create(&shallowProducer, creator2);
      shallowProducer.factory.Create(&shallowProducer, creator2);

      Ref<DeepProducer> justSomeExternalRef1 = &deepProducer;
      Ref<ShallowProducer> justSomeExternalRef2 = &shallowProducer;

      deepProducer.Teardown();
      shallowProducer.Teardown();
   }

   wrappedProducer.Reset();

   REQUIRE(memoryState.Assert());
   REQUIRE_FALSE(Allocator::CollectGarbage());
}
