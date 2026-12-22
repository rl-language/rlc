# enum_utils.rl

## Class EnumRange

### Methods
- **Function**: `get(Int x) -> T`
- **Function**: `size() -> Int`

## Free Functions

- **Function**: `range<T : Enum>(T t) -> EnumRange<T>`

## Traits

## Trait Enum

```text

Copyright 2024 Massimo Fioravanti

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

   http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

```

- **Function**: `max(T obj) -> Int`
- **Function**: `is_enum(T obj) -> Bool`
- **Function**: `as_int(T obj) -> Int`
- **Function**: `from_int(T obj, Int new_value)`
- **Function**: `as_string_literal(T obj) -> StringLiteral`
