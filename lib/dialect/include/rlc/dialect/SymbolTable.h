#pragma once

#include <memory>

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/StringMap.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/Operation.h"
#include "mlir/IR/TypeRange.h"
#include "mlir/IR/Value.h"
#include "mlir/IR/ValueRange.h"
#include "mlir/Transforms/DialectConversion.h"

namespace mlir::rlc
{
	class TraitDefinition;
	class ActionFunction;
	class TraitMetaType;
	class ShugarizedTypeAttr;

	template<typename T>
	class SymbolTable
	{
		public:
		explicit SymbolTable(SymbolTable* parent): parent(parent) {}
		SymbolTable(): parent(nullptr) {}

		T getOne(llvm::StringRef name) const
		{
			auto iter = values.find(name);
			if (iter == values.end())
			{
				if (parent == nullptr)
					return nullptr;
				return parent->getOne(name);
			}
			if (iter->second.size() >= 2)
				return nullptr;

			return iter->second.front();
		}

		bool outermostTableContains(llvm::StringRef name) const
		{
			return values.find(name) != values.end();
		}

		llvm::ArrayRef<T> get(llvm::StringRef name) const
		{
			auto iter = values.find(name);
			if (iter == values.end())
			{
				if (parent == nullptr)
					return {};
				return parent->get(name);
			}
			return iter->second;
		}

		// the values of name in the innermost scope where one satisfies filter
		template<typename Filter>
		llvm::ArrayRef<T> getIf(llvm::StringRef name, Filter filter) const
		{
			auto iter = values.find(name);
			if (iter != values.end() and llvm::any_of(iter->second, filter))
				return iter->second;
			if (parent == nullptr)
				return {};
			return parent->getIf(name, filter);
		}

		void add(llvm::StringRef name, T value)
		{
			assert(value != nullptr);
			values[name].insert(values[name].begin(), value);
			reverseValues[value.getAsOpaquePointer()] = name.str();
		}

		void erase(llvm::StringRef name, T value)
		{
			llvm::erase(values[name], value);
			reverseValues.erase(value.getAsOpaquePointer());
		}

		const llvm::StringMap<llvm::SmallVector<T, 2>>& allDirectValues()
		{
			return values;
		}

		[[nodiscard]] llvm::StringRef lookUpValue(T value) const
		{
			if (auto iter = reverseValues.find(value.getAsOpaquePointer());
					iter != reverseValues.end())
				return iter->second;

			if (parent == nullptr)
				return "";

			return parent->lookUpValue(value);
		}

		SymbolTable& getRoot()
		{
			SymbolTable* current = this;
			while (current->parent != nullptr)
				current = current->parent;
			return *current;
		}

		private:
		SymbolTable* parent;
		llvm::StringMap<llvm::SmallVector<T, 2>> values;
		std::map<const void*, std::string> reverseValues;
	};
	using ValueTable = SymbolTable<mlir::Value>;
	using TypeTable = SymbolTable<mlir::Type>;

	ValueTable makeValueTable(mlir::ModuleOp);

	// Name of the attribute that lists the unknown type names on what could not
	// be resolved before actions were type checked: the signature of a function,
	// a using declaration or the type pattern of a map rule.
	inline constexpr llvm::StringLiteral deferredTypeNamesAttr =
			"rlc.deferred_type_names";

	// If name refers to a function or a global whose type is resolved only
	// after actions are type checked, reports that it cannot be used by user
	// and returns true.
	bool emitErrorIfDeferred(mlir::Operation* user, llvm::StringRef name);
	TypeTable makeTypeTable(mlir::ModuleOp);

	// The written types whose class constrains its template parameters, and
	// where each was written.
	using PendingRequirements =
			llvm::SmallVector<std::pair<mlir::Location, mlir::Type>, 2>;

	class RLCTypeConverter
	{
		public:
		explicit RLCTypeConverter(mlir::ModuleOp op);
		explicit RLCTypeConverter(RLCTypeConverter* parentScopeConverter);
		RLCTypeConverter(const RLCTypeConverter&) = delete;
		RLCTypeConverter(RLCTypeConverter&&) = delete;
		RLCTypeConverter& operator=(const RLCTypeConverter&) = delete;
		RLCTypeConverter& operator=(RLCTypeConverter&&) = delete;
		~RLCTypeConverter() = default;

		mlir::TypeConverter& getConverter() { return converter; }
		const TypeTable& getTypes() const { return types; }
		TypeTable& getTypes() { return types; }
		void registerType(llvm::StringRef name, mlir::Type type)
		{
			types.add(name, type);
		}

		mlir::Type convertType(mlir::Type type)
		{
			return converter.convertType(type);
		}
		mlir::Type shugarizedConvertType(mlir::Type type)
		{
			return shugarizedConverter.convertType(type);
		}

		// What the first template parameters of a function stand for in a call
		// with written template arguments, as Int in make<Int>(). The others are
		// deduced. Emits an error and fails if they do not fit the parameters.
		mlir::FailureOr<llvm::SmallVector<mlir::Type>> bindFunctionArguments(
				llvm::StringRef function,
				llvm::ArrayRef<mlir::Type> parameters,
				llvm::ArrayRef<ShugarizedTypeAttr> written);

		// The types of the template arguments written in a valid call, keeping the
		// names of the aliases. Fails without fitting them to the parameters.
		mlir::FailureOr<llvm::SmallVector<mlir::Type>> convertFunctionArguments(
				llvm::ArrayRef<mlir::Type> parameters,
				llvm::ArrayRef<ShugarizedTypeAttr> written);

		void setErrorLocation(mlir::Location newLoc) { loc = newLoc; }

		// While set, a conversion that fails because a type name is unknown
		// appends the name to unknownNames instead of emitting an error. Other
		// failures are still reported. Converters of inner scopes created
		// afterwards inherit the setting.
		void setUnknownNamesSink(llvm::SmallVectorImpl<std::string>* unknownNames)
		{
			this->unknownNames = unknownNames;
		}

		// While set, calls to compile time functions written in type positions
		// are not evaluated, they are kept as unevaluated TypeCallType. Used while
		// type checking the body of a compile time function, whose calls are
		// evaluated when the function itself is evaluated. Converters of inner
		// scopes created afterwards inherit the setting.
		void setDeferCompileTimeCalls(bool defer) { deferCompileTimeCalls = defer; }

		// The types with requirements converted so far by this converter and by
		// those of its inner scopes, for emitRequirements.
		PendingRequirements& getPendingRequirements()
		{
			return *pendingRequirements;
		}

		private:
		TypeTable types;
		mlir::TypeConverter converter;
		mlir::TypeConverter shugarizedConverter;
		mlir::Location loc;
		llvm::SmallVectorImpl<std::string>* unknownNames = nullptr;
		mlir::ModuleOp module;
		bool deferCompileTimeCalls = false;
		// results of the compile time calls evaluated by this converter and by
		// the converters of its inner scopes, null when the evaluation failed. It
		// makes each call evaluated, and its errors reported, only once.
		std::shared_ptr<llvm::DenseMap<mlir::Type, mlir::Type>> evaluatedCalls;
		std::shared_ptr<PendingRequirements> pendingRequirements;
	};

	// The traits with arguments of the template parameters of an operation, as
	// the user wrote them, for the formatter: aliases and literals are not kept
	// in the checked parameters.
	inline constexpr llvm::StringLiteral writtenTraitsAttr = "written_traits";

	// Sets writtenTraitsAttr on op, whose parameters are still unchecked. It
	// holds the trait of each of them, or a unit attribute.
	void rememberWrittenTraits(
			mlir::Operation* op,
			mlir::ArrayAttr parameters,
			RLCTypeConverter& converter);

	class ModuleBuilder
	{
		private:
		class SymbolTableRAIIDeleater
		{
			public:
			SymbolTableRAIIDeleater(ModuleBuilder* builder): builder(builder)
			{
				builder->pushSymbolTable();
			}
			~SymbolTableRAIIDeleater() { builder->popSymbolTable(); }

			private:
			ModuleBuilder* builder;
		};
		void pushSymbolTable()
		{
			values.emplace_back(std::make_unique<ValueTable>(&getSymbolTable()));
			converter.emplace_back(
					std::make_unique<RLCTypeConverter>(&getConverter()));
		}
		void popSymbolTable()
		{
			assert(not values.empty());
			values.pop_back();
			converter.pop_back();
		}

		public:
		[[nodiscard]] SymbolTableRAIIDeleater addSymbolTable()
		{
			return SymbolTableRAIIDeleater(this);
		}

		ModuleBuilder(mlir::ModuleOp op, ValueTable* parentSymbolTable = nullptr);

		mlir::IRRewriter& getRewriter() { return rewriter; }

		ValueTable& getSymbolTable() { return *values.back(); }
		mlir::rlc::RLCTypeConverter& getConverter() { return *converter.back(); }

		mlir::Value getInitFunctionOf(mlir::Type type)
		{
			if (typeToInitFunction.count(type) == 0)
				return nullptr;
			return typeToInitFunction[type];
		}

		mlir::Value getDropFunctionOf(mlir::Type type)
		{
			if (typeToDropFunction.count(type) == 0)
				return nullptr;
			return typeToDropFunction[type];
		}

		bool isClassOfAction(mlir::Type type) const
		{
			return actionTypeToAction.count(type) != 0;
		}

		mlir::Value getActionOf(mlir::Type type) const
		{
			assert(isClassOfAction(type));
			return actionTypeToAction.at(type);
		}

		mlir::Type typeOfAction(mlir::rlc::ActionFunction& f);
		llvm::iterator_range<mlir::Operation**> actionStatementsOfAction(
				mlir::rlc::ActionFunction& val);

		llvm::iterator_range<std::string*> actionNames(mlir::Value val)
		{
			return actionDeclToActionNames[val];
		}

		llvm::ArrayRef<mlir::Operation*> actionFunctionValueToActionStatement(
				mlir::Value val)
		{
			return actionFunctionResultToActionStement[val];
		}

		mlir::rlc::TraitDefinition getTraitDefinition(
				mlir::rlc::TraitMetaType type);

		void addTraitToAviableOverloads(mlir::rlc::TraitMetaType trait);

		mlir::Value resolveFunctionCall(
				mlir::Operation* callSite,
				bool isMemberCall,
				llvm::StringRef name,
				mlir::ValueRange arguments,
				bool logErrors = true,
				llvm::ArrayRef<ShugarizedTypeAttr> templateArguments = {});

		// templateArguments are those written between < and >, if any
		mlir::Operation* emitCall(
				mlir::Operation* callSite,
				bool isMemberCall,
				llvm::StringRef name,
				mlir::ValueRange arguments,
				bool log = true,
				bool allowImplicitAssigns = true,
				llvm::ArrayRef<ShugarizedTypeAttr> templateArguments = {});

		ValueTable& getRootTable() { return values.front()->getRoot(); }

		// registers again every action of the module, forgetting erased ones
		void registerAllActions();
		void registerAction(mlir::Operation* op);
		void removeAction(mlir::Operation* op);
		void removeActionFromRootTable(mlir::Operation* op);
		void addActionToRootTable(mlir::Operation* op);

		mlir::Operation* getDeclarationOfType(mlir::Type t)
		{
			if (typeTypeDeclaration.contains(t))
				return typeTypeDeclaration.at(t);
			return nullptr;
		}

		bool isTemplateType(mlir::Type t);

		private:
		mlir::DenseMap<mlir::Type, bool> isTemplate;
		mlir::ModuleOp op;
		mlir::IRRewriter rewriter;
		std::vector<std::unique_ptr<ValueTable>> values;
		std::vector<std::unique_ptr<RLCTypeConverter>> converter;
		llvm::DenseMap<mlir::Type, mlir::Operation*> typeTypeDeclaration;
		llvm::DenseMap<mlir::Type, mlir::Value> typeToInitFunction;
		llvm::DenseMap<mlir::Type, mlir::Value> typeToDropFunction;
		llvm::DenseMap<mlir::Type, mlir::Value> actionTypeToAction;
		llvm::DenseMap<mlir::Value, mlir::Type> actionToActionType;
		llvm::DenseMap<mlir::Value, llvm::SmallVector<mlir::Operation*, 4>>
				actionFunctionResultToActionStement;
		llvm::DenseMap<mlir::Value, llvm::SmallVector<mlir::Operation*, 4>>
				actionDeclToActionStatements;
		llvm::DenseMap<mlir::Value, llvm::SmallVector<std::string, 4>>
				actionDeclToActionNames;
		llvm::StringMap<mlir::rlc::TraitDefinition> traits;
	};
}	 // namespace mlir::rlc
