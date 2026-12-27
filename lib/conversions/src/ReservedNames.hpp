/*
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
*/
#pragma once
#include <string>

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"

// Names of a Rulebook program can be keywords of the language of a wrapper,
// as `from` in Python. These functions return the name the wrapper uses
// instead, which has an underscore at the end, and return every other name as
// it is. JavaScript has its own in RLCToJavaScript.cpp.
//
// The interfaces in stdlib/ui read the wrappers of Python and JavaScript, so
// the names of ui/emitter.rl and of the runtimes must change together with
// these.
namespace mlir::rlc
{
	// fields, methods and the values of enums
	std::string pythonMember(llvm::StringRef name);
	// functions, classes and aliases, which must not replace what the wrapper
	// itself uses either
	std::string pythonGlobal(llvm::StringRef name);
	std::string pythonParameter(llvm::StringRef name);

	// Any name in the C headers, which C++ can include too.
	std::string cName(llvm::StringRef name);

	// C# has a way to write a name that is a keyword, `@lock`.
	std::string csharpName(llvm::StringRef name);

	// Ruby accepts keywords as names of methods, except for `class`, which would
	// replace the method that every object has.
	std::string rubyMethod(llvm::StringRef name);
	// a value of an enum is a method of its class, so it cannot be `new` either
	std::string rubyEnumValue(llvm::StringRef name);
	std::string rubyParameter(llvm::StringRef name);
	// The names of classes start with a capital letter in Ruby.
	std::string rubyClass(llvm::StringRef name);

	// The names of the parameters of a function, which remain distinct.
	class ParameterNames
	{
		public:
		ParameterNames(
				llvm::ArrayRef<llvm::StringRef> originals,
				std::string (*rename)(llvm::StringRef))
		{
			names.reserve(originals.size());
			for (auto original : originals)
			{
				std::string name = rename(original);
				while (name != original and
							 (llvm::is_contained(originals, name) or
								llvm::is_contained(names, name)))
					name += "_";
				names.push_back(std::move(name));
			}
			for (const auto& name : names)
				references.push_back(name);
		}
		ParameterNames(const ParameterNames&) = delete;
		ParameterNames& operator=(const ParameterNames&) = delete;

		llvm::StringRef operator[](size_t index) const { return references[index]; }
		size_t size() const { return references.size(); }
		llvm::ArrayRef<llvm::StringRef> get() const { return references; }

		private:
		llvm::SmallVector<std::string, 4> names;
		llvm::SmallVector<llvm::StringRef, 4> references;
	};
}	 // namespace mlir::rlc
