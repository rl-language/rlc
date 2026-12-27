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
#include "ReservedNames.hpp"

#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSet.h"

namespace mlir::rlc
{
	static const llvm::StringSet<> pythonKeywords = {
		"False",	"None",		"True",		"and",		"as",				"assert", "async",
		"await",	"break",	"class",	"continue", "def",		"del",		"elif",
		"else",		"except", "finally", "for",		"from",			"global", "if",
		"import", "in",			"is",			"lambda", "nonlocal", "not",		"or",
		"pass",		"raise",	"return", "try",		"while",		"with",		"yield",
	};

	// what the signatures of the wrapper use of its module, also in classes
	static const llvm::StringSet<> pythonUsedBySignatures = {
		"ctypes",
		"builtins",
	};

	// what the rest of the wrapper and its users read from its module
	static const llvm::StringSet<> pythonUsedByModule = {
		"lib",
		"wrappers",
		"signatures",
	};

	static const llvm::StringSet<> cKeywords = {
		// C
		"auto", "break", "case", "char", "const", "continue", "default", "do",
		"double", "else", "enum", "extern", "float", "for", "goto", "if", "inline",
		"int", "long", "register", "restrict", "return", "short", "signed",
		"sizeof", "static", "struct", "switch", "typedef", "typeof",
		"typeof_unqual", "union", "unsigned", "void", "volatile", "while",
		// C++, and the words that later versions of C took from it
		"alignas", "alignof", "and", "and_eq", "asm", "bitand", "bitor", "bool",
		"catch", "char8_t", "char16_t", "char32_t", "class", "compl", "concept",
		"consteval", "constexpr", "constinit", "const_cast", "co_await",
		"co_return", "co_yield", "decltype", "delete", "dynamic_cast", "explicit",
		"export", "false", "friend", "mutable", "namespace", "new", "noexcept",
		"not", "not_eq", "nullptr", "operator", "or", "or_eq", "private",
		"protected", "public", "reinterpret_cast", "requires", "static_assert",
		"static_cast", "template", "this", "thread_local", "throw", "true", "try",
		"typeid", "typename", "using", "virtual", "wchar_t", "xor", "xor_eq",
	};

	static const llvm::StringSet<> csharpKeywords = {
		"abstract", "as", "base", "bool", "break", "byte", "case", "catch", "char",
		"checked", "class", "const", "continue", "decimal", "default", "delegate",
		"do", "double", "else", "enum", "event", "explicit", "extern", "false",
		"finally", "fixed", "float", "for", "foreach", "goto", "if", "implicit",
		"in", "int", "interface", "internal", "is", "lock", "long", "namespace",
		"new", "null", "object", "operator", "out", "override", "params",
		"private", "protected", "public", "readonly", "ref", "return", "sbyte",
		"sealed", "short", "sizeof", "stackalloc", "static", "string", "struct",
		"switch", "this", "throw", "true", "try", "typeof", "uint", "ulong",
		"unchecked", "unsafe", "ushort", "using", "virtual", "void", "volatile",
		"while",
		// keywords only in some places, such as the names of classes
		"async", "await", "dynamic", "field", "file", "nameof", "partial", "record",
		"required", "scoped", "var", "where", "yield",
	};

	static const llvm::StringSet<> rubyKeywords = {
		"BEGIN",	"END",	 "alias", "and",		"begin",	"break", "case",
		"class",	"def",	 "do",		"else",		"elsif",	"end",	 "ensure",
		"false",	"for",	 "if",		"in",			"module", "next",	 "nil",
		"not",		"or",		 "redo",	"rescue", "retry",	"return", "self",
		"super",	"then",	 "true",	"undef",	"unless", "until", "when",
		"while",	"yield",
	};

	static std::string renamedIf(bool reserved, llvm::StringRef name)
	{
		return reserved ? (name + "_").str() : name.str();
	}

	std::string pythonMember(llvm::StringRef name)
	{
		return renamedIf(
				pythonKeywords.contains(name) or pythonUsedBySignatures.contains(name),
				name);
	}

	std::string pythonParameter(llvm::StringRef name)
	{
		return name == "lib" ? "lib_" : pythonMember(name);
	}

	std::string pythonGlobal(llvm::StringRef name)
	{
		return pythonUsedByModule.contains(name) ? (name + "_").str()
																						 : pythonMember(name);
	}

	std::string cName(llvm::StringRef name)
	{
		return renamedIf(cKeywords.contains(name), name);
	}

	std::string csharpName(llvm::StringRef name)
	{
		return csharpKeywords.contains(name) ? ("@" + name).str() : name.str();
	}

	std::string rubyMethod(llvm::StringRef name)
	{
		return renamedIf(name == "class", name);
	}

	std::string rubyParameter(llvm::StringRef name)
	{
		// self is the receiver
		if (name == "self")
			return "__self";
		std::string out = renamedIf(rubyKeywords.contains(name), name);
		// a name with a capital letter is a constant, which cannot be a parameter
		if (not out.empty() and llvm::isUpper(out[0]))
			out = "_" + out;
		return out;
	}

	std::string rubyEnumValue(llvm::StringRef name)
	{
		return renamedIf(name == "class" or name == "new", name);
	}

	std::string rubyClass(llvm::StringRef name)
	{
		std::string out = renamedIf(name == "BEGIN" or name == "END", name);
		if (not out.empty())
			out[0] = llvm::toUpper(out[0]);
		return out;
	}
}	 // namespace mlir::rlc
