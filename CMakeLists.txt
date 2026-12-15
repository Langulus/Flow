cmake_minimum_required(VERSION 3.30)
project(LangulusFlow
   VERSION         1.0.0
   DESCRIPTION     "Langulus flow library, and code parser"
   HOMEPAGE_URL    https://langulus.com
)

# Check if this project is built as standalone, or a part of something else		
if (PROJECT_IS_TOP_LEVEL OR NOT LANGULUS)
   set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)
   set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)
   set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/lib)
   include(LangulusUtilities.cmake)
   fetch_langulus_module(Annies GIT_TAG wip)
endif()

file(GLOB_RECURSE
   LANGULUS_FLOW_SOURCES 
   LIST_DIRECTORIES FALSE CONFIGURE_DEPENDS
   source/*.cpp
)

# Build and install Flow library												
add_langulus_component(LangulusFlow
   SOURCES ${LANGULUS_FLOW_SOURCES}
   INCLUDE_DIRECTORIES include
   COMPONENTS LangulusAnnies
)

if(LANGULUS_OPTION_TESTING)
   enable_testing()
   add_subdirectory(test)
endif()