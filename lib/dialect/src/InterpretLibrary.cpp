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

// Runs the smallest functions of Vector and String without interpreting them.
//
// Programs that write text, such as those that write an interface, spend most
// of their time copying characters: a statement for each one, thousands of
// times slower than here. What the functions below do is what
// stdlib/collections/vector.rl and stdlib/string.rl say, so a change there must
// be made here too.
//
// Nothing here fails. When something is not as expected, such as an index that
// is out of bounds, the function is interpreted, and reports the error.

#include "llvm/ADT/StringSwitch.h"
#include "llvm/Support/Path.h"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Lifecycle.hpp"
#include "rlc/dialect/Operations.hpp"

using namespace mlir::rlc;

namespace
{
	enum class Library : int
	{
		none,
		exportAlways,
		vectorInit,
		vectorDrop,
		vectorRelease,
		vectorSize,
		vectorGet,
		vectorBack,
		vectorAppend,
		vectorAssign,
		vectorReserveMore,
		stringInit,
		stringSize,
		stringGet,
		stringAppend,
		stringEqual,
	};

	using Kind = CtValue::Kind;

	// which of the functions above fun is, from its class, its name and the
	// file of the standard library that defines it
	Library classify(mlir::Operation* op)
	{
		auto fun = mlir::dyn_cast<FunctionOp>(op);
		if (not fun or not fun.getPrecondition().empty())
			return Library::none;
		auto inputs = fun.getFunctionType().getInputs();
		auto position = fun.getLoc()->findInstanceOf<mlir::FileLineColLoc>();
		if (inputs.empty() or not position)
			return Library::none;
		if (not fun.getIsMemberFunction())
			return fun.getUnmangledName() == "export_always" and
										 inputs.size() == 1 and
										 llvm::sys::path::filename(position.getFilename()) ==
												 "export.rl"
								 ? Library::exportAlways
								 : Library::none;
		auto cls = mlir::dyn_cast<ClassType>(inputs[0]);
		if (not cls)
			return Library::none;
		auto path = position.getFilename().getValue();
		auto file = llvm::sys::path::filename(path);
		auto folder = llvm::sys::path::filename(llvm::sys::path::parent_path(path));
		size_t count = inputs.size();
		auto name = fun.getUnmangledName();
		if (cls.getName() == "Vector" and file == "vector.rl" and
				folder == "collections")
		{
			auto [found, arguments] =
					llvm::StringSwitch<std::pair<Library, size_t>>(name)
							.Case("init", { Library::vectorInit, 1 })
							.Case("drop", { Library::vectorDrop, 1 })
							.Case("_release", { Library::vectorRelease, 3 })
							.Case("size", { Library::vectorSize, 1 })
							.Case("get", { Library::vectorGet, 2 })
							.Case("back", { Library::vectorBack, 1 })
							.Case("append", { Library::vectorAppend, 2 })
							.Case("assign", { Library::vectorAssign, 2 })
							.Case("reserve_more", { Library::vectorReserveMore, 2 })
							.Default({ Library::none, 0 });
			return arguments == count ? found : Library::none;
		}
		if (cls.getName() == "String" and file == "string.rl")
		{
			auto [found, arguments] =
					llvm::StringSwitch<std::pair<Library, size_t>>(name)
							.Case("init", { Library::stringInit, 1 })
							.Case("size", { Library::stringSize, 1 })
							.Case("get", { Library::stringGet, 2 })
							.Case("append", { Library::stringAppend, 2 })
							.Case("equal", { Library::stringEqual, 2 })
							.Default({ Library::none, 0 });
			return arguments == count ? found : Library::none;
		}
		return Library::none;
	}

	// The fields of a Vector whose elements are scalars or anything else.
	struct VectorParts
	{
		CtValue* data = nullptr;
		CtValue* size = nullptr;
		CtValue* capacity = nullptr;
		mlir::Type element;

		int64_t getSize() const { return size->getInt(); }
		int64_t getCapacity() const { return capacity->getInt(); }
		std::deque<CtValue>& elements() const
		{
			return data->getPointer()->elements;
		}
		bool holdsScalars() const { return isCopiedScalar(element); }
		void setSize(int64_t value) const { *size = CtValue::integer(value, 64); }
		void setCapacity(int64_t value) const
		{
			*capacity = CtValue::integer(value, 64);
		}
	};

	// The fields of value if it is a Vector, whatever they hold.
	std::optional<VectorParts> fieldsOf(CtValue& value)
	{
		auto* composite = value.getComposite();
		if (composite == nullptr or composite->fields.size() != 3)
			return std::nullopt;
		auto cls = mlir::dyn_cast<ClassType>(composite->type);
		if (not cls or cls.getName() != "Vector")
			return std::nullopt;
		auto members = cls.getMembers();
		auto data = mlir::dyn_cast<OwningPtrType>(members[0].getType());
		if (not data or members[0].getName() != "_data" or
				members[1].getName() != "_size" or members[2].getName() != "_capacity")
			return std::nullopt;
		return VectorParts{ &composite->fields[0],
												&composite->fields[1],
												&composite->fields[2],
												data.getUnderlying() };
	}

	// The fields of value if it is a Vector that was initialized and whose
	// memory is as large as it says.
	std::optional<VectorParts> vectorOf(CtValue& value)
	{
		auto parts = fieldsOf(value);
		if (not parts or parts->data->getKind() != Kind::pointer or
				parts->size->getKind() != Kind::integer or
				parts->capacity->getKind() != Kind::integer)
			return std::nullopt;
		int64_t size = parts->getSize();
		int64_t capacity = parts->getCapacity();
		if (size < 0 or size > capacity)
			return std::nullopt;
		if (capacity == 0)
			return parts;
		auto* block = parts->data->getPointer();
		if (block == nullptr or block->freed or
				static_cast<int64_t>(block->elements.size()) != capacity)
			return std::nullopt;
		return parts;
	}

	// The bytes of a String: a vector that ends with a zero byte.
	std::optional<VectorParts> stringOf(CtValue& value)
	{
		auto* composite = value.getComposite();
		if (composite == nullptr or composite->fields.size() != 1)
			return std::nullopt;
		auto cls = mlir::dyn_cast<ClassType>(composite->type);
		if (not cls or cls.getName() != "String")
			return std::nullopt;
		auto parts = vectorOf(composite->fields[0]);
		if (not parts or parts->getSize() < 1)
			return std::nullopt;
		auto byte = mlir::dyn_cast<IntegerType>(parts->element);
		if (not byte or byte.getSize() != 8)
			return std::nullopt;
		return parts;
	}

	void release(CtHeapBlock* block)
	{
		if (block == nullptr)
			return;
		block->freed = true;
		block->elements.clear();
	}

	CtValue zeroOf(mlir::Type scalar)
	{
		if (auto integer = mlir::dyn_cast<IntegerType>(scalar))
			return CtValue::integer(0, integer.getSize());
		if (mlir::isa<BoolType>(scalar))
			return CtValue::boolean(false);
		return CtValue::real(0);
	}

	// Vector._copy_to_new_memory and _release, for scalars.
	void grow(CtSession& session, const VectorParts& vector, int64_t target)
	{
		int64_t capacity = vector.getCapacity() == 0 ? target : target * 2;
		int64_t size = vector.getSize();
		auto* old = vector.getCapacity() == 0 ? nullptr : vector.data->getPointer();
		auto* block = session.allocate(vector.element, 0);
		if (old != nullptr)
			block->elements.assign(
					old->elements.begin(), old->elements.begin() + size);
		block->elements.resize(capacity, zeroOf(vector.element));
		release(old);
		*vector.data = CtValue::pointer(block);
		vector.setCapacity(capacity);
	}

	void initVector(const VectorParts& vector)
	{
		vector.setSize(0);
		vector.setCapacity(0);
		*vector.data = CtValue::pointer(nullptr);
	}

	// Vector.append, for scalars. value is a copy, since it can be an element
	// of the vector.
	void append(CtSession& session, const VectorParts& vector, CtValue value)
	{
		int64_t size = vector.getSize();
		if (size == vector.getCapacity())
			grow(session, vector, size + 1);
		vector.elements()[size] = std::move(value);
		vector.setSize(size + 1);
	}

	// the characters of a literal before its terminator
	std::optional<llvm::StringRef> literalOf(CtValue& value)
	{
		if (value.getKind() != Kind::attribute)
			return std::nullopt;
		auto literal =
				mlir::dyn_cast_or_null<mlir::StringAttr>(value.getAttribute());
		if (not literal)
			return std::nullopt;
		return literal.getValue().take_until([](char c) { return c == '\0'; });
	}

	std::optional<CtValue> runVector(
			Library function,
			CtSession& session,
			llvm::ArrayRef<CtValue*> arguments,
			CtValue** returnedSlot)
	{
		if (function == Library::vectorInit)
		{
			auto vector = fieldsOf(*arguments[0]);
			if (not vector)
				return std::nullopt;
			initVector(*vector);
			return CtValue();
		}
		if (function == Library::vectorRelease)
		{
			// the memory is no longer that of the vector
			auto vector = fieldsOf(*arguments[0]);
			if (not vector or arguments[1]->getKind() != Kind::pointer or
					arguments[2]->getKind() != Kind::integer)
				return std::nullopt;
			if (arguments[2]->getInt() == 0)
				return CtValue();
			auto* block = arguments[1]->getPointer();
			if (not vector->holdsScalars() or block == nullptr or block->freed)
				return std::nullopt;
			release(block);
			return CtValue();
		}

		auto vector = vectorOf(*arguments[0]);
		if (not vector)
			return std::nullopt;
		int64_t size = vector->getSize();
		switch (function)
		{
			case Library::vectorSize:
				return CtValue::integer(size, 64);
			case Library::vectorGet:
			case Library::vectorBack: {
				if (function == Library::vectorGet and
						arguments[1]->getKind() != Kind::integer)
					return std::nullopt;
				int64_t index =
						function == Library::vectorBack ? size - 1 : arguments[1]->getInt();
				if (returnedSlot == nullptr or index < 0 or index >= size)
					return std::nullopt;
				*returnedSlot = &vector->elements()[index];
				return CtValue();
			}
			case Library::vectorDrop:
				if (vector->getCapacity() != 0)
				{
					if (not vector->holdsScalars())
						return std::nullopt;
					release(vector->data->getPointer());
				}
				vector->setSize(0);
				vector->setCapacity(0);
				return CtValue();
			case Library::vectorAppend:
				if (not vector->holdsScalars() or not arguments[1]->isInitialized())
					return std::nullopt;
				append(session, *vector, *arguments[1]);
				return CtValue();
			case Library::vectorReserveMore: {
				if (arguments[1]->getKind() != Kind::integer)
					return std::nullopt;
				int64_t more = arguments[1]->getInt();
				if (more <= vector->getCapacity() - size)
					return CtValue();
				// interpreting it says what is wrong with such a size
				if (not vector->holdsScalars() or more > (int64_t(1) << 32))
					return std::nullopt;
				grow(session, *vector, size + more);
				return CtValue();
			}
			case Library::vectorAssign: {
				auto other = vectorOf(*arguments[1]);
				if (not other or other->element != vector->element or
						not vector->holdsScalars())
					return std::nullopt;
				int64_t count = other->getSize();
				if (other->data == vector->data)
					return CtValue();
				if (count <= vector->getCapacity())
				{
					if (vector->getCapacity() == 0)
						return CtValue();
					auto& elements = vector->elements();
					if (count != 0)
						std::copy_n(other->elements().begin(), count, elements.begin());
					for (int64_t index = count; index < size; index++)
						elements[index] = zeroOf(vector->element);
					vector->setSize(count);
					return CtValue();
				}
				auto* old =
						vector->getCapacity() == 0 ? nullptr : vector->data->getPointer();
				auto* block = session.allocate(vector->element, 0);
				block->elements.assign(
						other->elements().begin(), other->elements().begin() + count);
				release(old);
				*vector->data = CtValue::pointer(block);
				vector->setSize(count);
				vector->setCapacity(count);
				return CtValue();
			}
			default:
				return std::nullopt;
		}
	}

	std::optional<CtValue> runString(
			Library function,
			CtSession& session,
			llvm::ArrayRef<CtValue*> arguments,
			CtValue** returnedSlot)
	{
		if (function == Library::stringInit)
		{
			auto* composite = arguments[0]->getComposite();
			auto vector = composite != nullptr and composite->fields.size() == 1
												? fieldsOf(composite->fields[0])
												: std::nullopt;
			if (not vector or not vector->holdsScalars())
				return std::nullopt;
			initVector(*vector);
			append(session, *vector, CtValue::integer(0, 8));
			return CtValue();
		}

		auto string = stringOf(*arguments[0]);
		if (not string)
			return std::nullopt;
		int64_t size = string->getSize();
		switch (function)
		{
			case Library::stringSize:
				return CtValue::integer(size - 1, 64);
			case Library::stringGet: {
				if (returnedSlot == nullptr or arguments[1]->getKind() != Kind::integer)
					return std::nullopt;
				int64_t index = arguments[1]->getInt();
				if (index < 0 or index >= size)
					return std::nullopt;
				*returnedSlot = &string->elements()[index];
				return CtValue();
			}
			case Library::stringAppend: {
				if (arguments[1]->getKind() == Kind::integer)
				{
					string->elements()[size - 1] = *arguments[1];
					append(session, *string, CtValue::integer(0, 8));
					return CtValue();
				}
				if (auto literal = literalOf(*arguments[1]))
				{
					int64_t length = literal->size();
					if (size + length > string->getCapacity())
						grow(session, *string, size + length);
					auto to = string->elements().begin() + (size - 1);
					for (char c : *literal)
						*to++ = CtValue::integer(c, 8);
					*to = CtValue::integer(0, 8);
					string->setSize(size + length);
					return CtValue();
				}
				auto other = stringOf(*arguments[1]);
				if (not other)
					return std::nullopt;
				int64_t count = other->getSize();
				if (size + count > string->getCapacity())
					grow(session, *string, size + count);
				// the other can be the same string, which has just moved
				auto& from = other->elements();
				auto& to = string->elements();
				for (int64_t index = 0; index != count - 1; index++)
				{
					CtValue character = from[index];
					to[size - 1 + index] = std::move(character);
				}
				to[size - 1 + count - 1] = CtValue::integer(0, 8);
				string->setSize(size - 1 + count);
				return CtValue();
			}
			case Library::stringEqual: {
				auto& characters = string->elements();
				auto same = [&](int64_t length, auto get) {
					for (int64_t index = 0; index != length; index++)
						if (characters[index].getKind() != Kind::integer or
								characters[index].getInt() != get(index))
							return false;
					return true;
				};
				if (auto literal = literalOf(*arguments[1]))
					return CtValue::boolean(
							static_cast<int64_t>(literal->size()) == size - 1 and
							same(size - 1, [&](int64_t index) {
								return static_cast<int64_t>(
										static_cast<int8_t>((*literal)[index]));
							}));
				auto other = stringOf(*arguments[1]);
				if (not other)
					return std::nullopt;
				auto& others = other->elements();
				return CtValue::boolean(
						other->getSize() == size and same(size - 1, [&](int64_t index) {
							return others[index].getInt();
						}));
			}
			default:
				return std::nullopt;
		}
	}
}	 // namespace

std::optional<CtValue> mlir::rlc::callLibraryFunction(
		CtSession& session,
		mlir::Operation* fun,
		llvm::ArrayRef<CtValue*> arguments,
		CtValue** returnedSlot)
{
	auto [known, added] = session.libraryFunctions.try_emplace(fun, 0);
	if (added)
		known->second = static_cast<int>(classify(fun));
	auto function = static_cast<Library>(known->second);
	if (function == Library::none)
		return std::nullopt;
	if (function == Library::exportAlways)
	{
		auto name = literalOf(*arguments[0]);
		if (not name)
			return std::nullopt;
		session.exports.insert(mlir::StringAttr::get(fun->getContext(), *name));
		return CtValue();
	}
	if (function >= Library::stringInit)
		return runString(function, session, arguments, returnedSlot);
	return runVector(function, session, arguments, returnedSlot);
}
