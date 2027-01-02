/*
Copyright 2026 Massimo Fioravanti

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

	 http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
*/
#pragma once

#include <string>

#include "llvm/ADT/StringRef.h"

// Changes a program the way someone who is writing it does: stops in the
// middle of a word, deletes, swaps and repeats words and lines, and starts new
// statements. The same seed always makes the same change.
std::string editProgram(llvm::StringRef program, unsigned seed);
