[![Langulus::Flow CI](https://github.com/Langulus/Flow/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Langulus/Flow/actions/workflows/ci.yml)

# Langulus::Flow

Langulus Flow is an interpreted, esoteric, semi-functional language implemented
by the Langulus Flow library. A script is parsed into Langulus containers,
reflected types, tags, recipes, missing-value markers, and verbs. The resulting
flow can then be executed against a `Thing` or another Langulus execution
context.

Flow is type-erased: scripts do not need to name concrete module classes. Types, tags, verbs and constants are 
registered with RTTI reflection and later resolved by name.

## C++ API

The source text type is `Langulus::Flow::Code`, derived from `Langulus::Text`.

```cpp
#include <Langulus/Code.hpp>

auto code = "`plural` = index::many"_code;
Many result = code.Parse();
```

- `"text"_code` constructs a `Flow::Code` literal.
- `"text"_parse` constructs and immediately parses a script, resulting in a `Many` container. 
  The parsed script (also called flow) may resemble an entire AST, if the script is complex enough.
- `Code::Parse(true)`, the default, attempts to execute pure operations at
  compile time and substitutes their output (analogous to `constexpr`).
- `Code::Parse(false)` disables this optimization, preserving parsed operations
  for later execution.

`Thing::Run()` parses and executes a script in the current Thing context. It
returns the resulting `Many` value. The execution API allows for two main practices:

```cpp
#include <Langulus/Thing.hpp>
Thing some_object;
// A bit slower, because it requires a parsing phase:
some_object.Run("? create Window"); 

#include <Langulus/CppAPI/Platform.hpp>
// Faster, but needs more includes:
Verbs::Create {MetaDataOf<Things::Window>()}.In(&some_object).Run(); 
```

Both examples have the same effect.

For code that only needs the verb interfaces, `Verbs/SelectCore.hpp` and
`Verbs/CreateCore.hpp` avoid their aggregate headers' text or descriptor
implementations. Include the corresponding `Verbs/Select.hpp` or
`Verbs/Create.hpp` before using verb text serialization, and include the
relevant `Annies/Functional` headers for container operations. Ability
declarations remain visible through `CreateCore.hpp`. Constructing `Create`
with only its core header also requires `Annies/Functional/Compare.hpp` and
`Annies/Functional/Insert.hpp` for recipe reflection.

## Missing and future values

The `?` and `??` operators represent missing past and future values.
They are analogous to C++ linking points: they act like missing externals until
you provide something for them to link with, such as additional prompts or context.
They can occur after a type name or a list of type names, in order to constrain the required past/future.

| Syntax | State |
|---|---|
| `?` | Past / context-provided value |
| `??` | Future / argument or unresolved value |

Examples:

```c
// In the available context: create something that will be provided in the future
? create ??
// In the available context: create a name with text contents that will be provided in the future
? create name(Text??)
// In the available context: create a Thing either with Window or User component.
// If a module doesn't provide reflection for `Window`, only User is created. If both are available, the framework will
// add both Things as OR children - the hierarchy splits into parallel "worlds", and the context becomes ambiguous.
? create Thing(Window or User)
// Associate the string `is` with the code block {? = ??}.
// The codeblock itself means "in the available context: associate with whatever is provided in the future"
`is` = {? = ??}
```

Past values refer to an execution context or source. Future values refer to
required arguments or values that must be supplied before execution.

Nested missing values and tagged missing values can be composed inside recipes
and descriptors.

## Lexical elements

Whitespace and control characters at or below ASCII space are ignored. The
parser also skips block comments and line comments.

| Syntax | Meaning |
|---|---|
| `// text` | Line comment, ending at newline |
| `/* text */` | Block comment |
| `"text"` | Double-quoted text value |
| `` `text` `` | Backtick-quoted text value |
| `'c'` | Single-character value |
| `0x12ab` | Byte sequence |
| `{ text }` | Nested Flow code |
| `( ... )` | Ordered content scope |
| `[ ... ]` | Alternate square-bracketed content scope (will be used to specify closed/open ranges in the future) |
| `, ` | Ordered AND / sequence |
| `; ` | Unordered AND |
| ` or ` | OR |

Names are generally case-insensitive, although first letter of a type definition is always capitalized, while tags and verbs are fully lowercased.
This often helps with disambiguation, since tags and verbs are also reflected as types, and may share the same names.
A keyword is made from letters and
digits and can be qualified with `::`, for example `Tags::Name`,
`Thing(User)`, or `Index::Many`.

Keywords are disambiguated against the reflection registry as a data type, tag,
verb, or constant. Unknown names are parser errors. Verbs (functions) can also
be registered as symbolic or named operators.

Square-bracketed scopes use the same recipe/tag/verb binding rules as
parenthesized scopes. Brackets do not, by themselves, imply OR; OR alternatives
require the ` or ` operator.

## Literal values

### Numbers

Integer and real literals are parsed by `NumberParser`.

```c
1
-0.2
3.14
```

The exact numeric type is selected by conversion into the framework's `Real`
and integer types.

### Text

Double quotes and backticks both produce text values:

```js
"hello"
`plural`
```

### Characters

A single character delimited by apostrophes becomes a character value:

```c
','
```

### Bytes

A `0x` prefix introduces hexadecimal bytes. Digits and hexadecimal letters
`a` through `f` are accepted:

```c
0x1a2b
```

## Scopes

Parentheses and square brackets group content. A scope following a reflected
data type, tag, or verb supplies arguments or descriptor content.

Examples:

```cpp
// select a Thing satisfying the given parts
?.Thing(Universe, Window, Temporal)
// instantiate a Tags::Name with missing text in it
name(Text??)
// Destroy everything in the current context
? destroy(Index::All) 
```

Scopes are interpreted according to the element before them:

- A data type receives a descriptor scope and is internally memoized as a `Recipe`.
- A tag receives data contents and creates a tagged `Many` container.
- A verb receives its arguments.
- An untyped scope composes its parsed contents directly into a `Many`

Closing `)` or `]` is required. Nested code scopes use `{` and `}`.

## Containers and alternatives

Commas create ordered AND containers. Semicolons create unordered AND
containers. The word `or` creates an OR container - forms a logical disjunction. 

```js
(A, B)
(A; B)
(A or B)
```

OR containers preserve alternatives for execution and can be used in types,
descriptors, and verb arguments.
This allows us to encode ambiguity and uncertainty in the scripts.

## Verbs

Verbs are reflected operators. A verb name is matched against the reflection
registry and then composed with the parsed LHS context and RHS arguments.

Both named and symbolic forms are supported. Example named verbs:

```js
// Both forms of the 'associate' verb are valid:
`plural` associate index::many
`plural` = index::many

? create Thing(User)
number >< number??
```

The parser creates a verb with:
- the parsed left-hand context,
- the parsed right-hand arguments,
- optional charge values,
- the verb's reflected precedence.

A verb may be executable entirely at parse time. When optimization is enabled,
the parser runs a pure, non-flow-dependent verb and substitutes its output.
Otherwise, the verb remains in the parsed flow for later execution.

### Charges

Verbs and Recipes (data types with associated content) can be charged by placing modifiers after their keyword:

| Charge | Syntax | Default role |
|---|---|---|
| Mass | `*N` | Multiplicity or negative mass - enables "undoing", or repeating actions |
| Rate | `^N` | Execution rate - encodes repetition |
| Time | `@N` | Temporal phase - encodes relative time |
| Precedence | `!N` | Operator priority |

Examples:

```c++
// Create 5 names, starting at time 1, repeating three times per update.
// Precedence of 2 defines how this action is integrated with other actions in the current context.
? create @ 1 ! 2 ^ 3 * 5 Name(Text??)

// Negative mass requests the antonym/removal side of an operation
create*-1 Thing(??)
// Destroy is also a reflected negative name for Create
destroy Thing(??)

// Note: charges can't be used on operators
? conjunct!4 (??)
? ,!4 (??) // not allowed, despite ',' being reflected as conjunct
```

Negative charges are written with a repeated or prefixed minus form:

```py
? create @-0.2!-0.3^-0.4*-0.5 Thing(??)
```

Charges may be keywords or numbers that convert to `Real`; scoped expressions
can also provide charge values. Whitespace between a verb and its charge is
allowed.

Charge precedence is used to delay or prioritize reflected operations while
parsing. A verb with lower priority may remain pending until higher-priority
content is consumed.

## Selection operators

Flow can refer to a named part or select a type/idea from the current Thing
context.

| Syntax | Meaning |
|---|---|
| `#name` | Select a `Thing` by name |
| `#"name with spaces"` | Select a `Thing` by name, allowing for spaces |
| `##name` | Select an `Idea` by name |
| `##name(optional arguments)` | Select an `Idea` by name, and supplying it with content |
| `##"name with spaces"` | Select an `Idea` by name, allowing for spaces |
| `##"name with spaces"(optional arguments)` | Select an `Idea` by name, allowing for spaces, and supplying it with content |

`#name` is parsed as an implicit `select` verb, like:
```c
// Find a thing called by the string after #
?.Thing(name("provided name after the # operator"))
```

`##name` is parsed as an implicit `select` operation for an idea, optionally
followed by a scope that provides future arguments:
```c
// Find an idea called by the string after ##, and then execute it as a script, with the provided contents
?.Idea(name("provided name after the ## operator")) do ??
```


## Namespaces and reflection

The `::` operator qualifies a reflected name:

```cpp
Tags::Name
index::many
Langulus::Things::Window
```

Reflected data types, tags, constants, and verbs are resolved
through the managed reflection registry. Managed reflection is required for
keyword resolution.

The parser may disambiguate a keyword as several kinds of reflections at once.
For example, a tag can mean both a container, and a meta tag definition, depending on context.

## Code blocks and code values

Braces create nested code text rather than a normal parser scope:

```c
{ Entity(past?, future?) }
```

Nested `{` and `}` pairs are tracked by the parser. A code block can be stored
as text and later parsed and executed on demand in some newly generated context.

## Scene and entity construction

Reflection makes type names sufficient for scene assembly.

```text
Thing(Universe, Window, Temporal)
```

This script describes a `Thing` recipe containing `Universe`, `Window`, and
`Temporal` component types.

Combined with create and missing-value markers, scripts can describe:

```text
? create Thing(User)
? create Name(Text??)
```

Concrete modules loaded at runtime provide implementations for reflected
module and component interfaces. The script itself remains independent of the
module implementation. If you swap the Vulkan module with an FTXUI module, you will use the same scripts, but produce console graphics, instead of GPU accelerated graphics.

## Parsing algorithm

The parser processes source from left to right:

1. Skip whitespace and comments.
2. Parse reflected verb operators.
3. Parse keywords and reflected names.
4. Parse numbers.
5. Parse built-in scopes and literal delimiters.
6. Compose the result into `Many`.

Unknown text is scanned until a recognizable parser element is found. Parsed
characters must be consumed; unconsumed trailing text produces a warning.
Malformed scopes, unknown keywords, missing closing delimiters, and invalid
charge values are parser errors.

## Optimization and execution

`Parse(true)` attempts compile-time execution for:

- pure, non-flow-dependent verbs,
- operations that can satisfy themselves from the currently parsed context,
- simple container composition.

If compile-time execution is not possible or fails, the verb is retained as an
instruction in the returned flow.

At execution time:

- `Many` containers are executed recursively.
- AND flows execute their elements and compose the outputs.
- OR flows preserve alternatives.
- tags and recipes are executed in their contained descriptors.
- missing values remain unresolved unless supplied by the environment.
- verbs are copied into a mutable form and dispatched against the environment.

## Serialization

`Code` can serialize executable values and recipes back to text. 
Serialization is designed to be isomorphic for `Code`: Flow text is a critical
lossless conversion for script containers.