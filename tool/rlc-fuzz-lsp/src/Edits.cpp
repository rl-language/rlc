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
#include "Edits.hpp"

#include <random>

#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"

using namespace llvm;

namespace
{
	bool isWordCharacter(char c) { return isAlnum(c) or c == '_'; }

	// the words and the symbols of a program, without the spaces
	SmallVector<StringRef> wordsOf(StringRef program)
	{
		SmallVector<StringRef> words;
		while (not(program = program.ltrim()).empty())
		{
			size_t size = program.take_while(isWordCharacter).size();
			words.push_back(program.take_front(std::max<size_t>(size, 1)));
			program = program.drop_front(words.back().size());
		}
		return words;
	}

	// what someone types at the start of something new
	constexpr StringLiteral Beginnings[] = {
		"act ",			 "act<T",		 "act new -> New = ",
		"act next(", "actions:", "can ",
		"cls ",			 "cls<T> ",	 "const ",
		"ctx ",			 "enum ",		 "for x in ",
		"frm ",			 "fun ",		 "fun<T",
		"if ",			 "import ",	 "let x = ",
		"map ",			 "return ",	 "subaction* ",
		"trait<T> ", "using ",	 "while ",
		"Int[",			 "(",				 "[",
		"<",				 "{",				 ":",
		".",				 " is ",		 " | "
	};

	class Editor
	{
		public:
		Editor(StringRef program, unsigned seed)
				: program(program), words(wordsOf(program)), random(seed)
		{
			program.split(lines, '\n');
		}

		std::string edit()
		{
			if (words.empty())
				return any(ArrayRef(Beginnings)).str();

			StringRef word = any(ArrayRef(words));
			size_t begin = word.begin() - program.begin();
			size_t end = word.end() - program.begin();
			size_t inside = begin + below(word.size() + 1);
			size_t line = below(lines.size());

			switch (below(10))
			{
				// the rest of the file is not written yet
				case 0:
					return replace(inside, program.size(), "");
				// half a word, or none of it
				case 1:
				case 2:
					return replace(inside, end, "");
				case 3:
					return replace(begin, end, any(ArrayRef(words)));
				case 4:
					return replace(begin, begin, (any(ArrayRef(words)) + " ").str());
				case 5:
					return replace(begin, begin, any(ArrayRef(Beginnings)));
				case 6:
					lines.erase(lines.begin() + line);
					return join(lines, "\n");
				case 7:
					std::swap(lines[line], lines[below(lines.size())]);
					return join(lines, "\n");
				case 8:
					lines.insert(lines.begin() + line, lines[below(lines.size())]);
					return join(lines, "\n");
				// a new line, as indented as the one it is written before
				default: {
					StringRef next = lines[line];
					std::string typed =
							next.take_front(next.size() - next.ltrim().size()).str();
					typed += any(ArrayRef(Beginnings));
					lines.insert(lines.begin() + line, typed);
					return join(lines, "\n");
				}
			}
		}

		private:
		size_t below(size_t limit) { return random() % limit; }

		template<typename T>
		StringRef any(ArrayRef<T> options)
		{
			return options[below(options.size())];
		}

		std::string replace(size_t begin, size_t end, const Twine& text)
		{
			return (program.take_front(begin) + text + program.drop_front(end)).str();
		}

		StringRef program;
		SmallVector<StringRef> words;
		SmallVector<StringRef> lines;
		std::minstd_rand random;
	};
}	 // namespace

std::string editProgram(StringRef program, unsigned seed)
{
	// most of the edits are single ones, since errors hide each other
	std::string edited = program.str();
	std::minstd_rand random(seed);
	do
		edited = Editor(edited, random()).edit();
	while (random() % 3 == 0);
	return edited;
}
