#ifndef __RLC_DIALECT__
#define __RLC_DIALECT__
// Include the definition of the necessary tablegen constructs for defining
// our dialect. 
include "mlir/IR/DialectBase.td"

// Here is a simple definition of a dialect.
def RLC_Dialect : Dialect {
  let summary = "Rlc dialect.";
  let description = [{
	very important
  }];
  let hasConstantMaterializer = 1;

  /// This is the namespace of the dialect. It is used to encapsulate the sub-components
  /// of the dialect, such as operations ("my_dialect.foo").
  let name = "rlc";

  /// The C++ namespace that the dialect, and its sub-components, get placed in.
  let cppNamespace = "::mlir::rlc";
  let useDefaultTypePrinterParser = 0;
  let useDefaultAttributePrinterParser = 0;

  let dependentDialects = [
	"LLVM::LLVMDialect"
  ];
  let extraClassDeclaration = [{
	void registerTypes();
	void registerAttrs();
	void registerOperations();

	mlir::Attribute parseAttribute(mlir::DialectAsmParser &parser, Type type) const override;
	void printAttribute(
		mlir::Attribute attribute, mlir::DialectAsmPrinter &printer) const override;

	mlir::Type parseType(mlir::DialectAsmParser &parser) const override;
	void printType(
		mlir::Type type, mlir::DialectAsmPrinter &printer) const override;

	// Names given by using declarations to classes whose template arguments
	// hold values, as Turn in using Turn = Label<Text{...}>. Mangled names, and
	// so wrappers, use them in place of the long names the values make.
	llvm::DenseMap<mlir::Type, std::string> valueTypeNames;

	// What a template class asks of its arguments, as cls<Widget K> Framed
	// asks that K implements Widget. It is kept out of the type of the class,
	// so that a type is the same whether or not it is constrained.
	struct ClassRequirements
	{
		struct Requirement
		{
			mlir::Type type;
			// null when what is asked is that the requirements of type hold, as
			// for a field that has a constrained class
			mlir::StringAttr trait;
		};
		llvm::SmallVector<mlir::Type, 2> parameters;
		llvm::SmallVector<Requirement, 2> required;
	};
	llvm::StringMap<ClassRequirements> classRequirements;
	// The trait that map NAME -> Trait asks of what its rules give, by the name
	// of the map. The rules can be in other files.
	llvm::StringMap<mlir::StringAttr> mapTraits;
	// The types that were found to implement a trait, for the checks of classes
	// and maps.
	llvm::DenseSet<std::pair<mlir::Type, mlir::Type>> satisfiedTraits;
	// The same by the name of the trait, which is what a map knows. Rules are
	// evaluated often, and finding the trait takes time.
	llvm::DenseSet<std::pair<mlir::Type, mlir::StringAttr>> checkedMapResults;
	// The results of compile time functions whose classes, nested ones too, had
	// their requirements checked.
	llvm::DenseSet<mlir::Type> checkedResults;
	// The types whose requirements hold. Functions are only added, so a type
	// that is here stays here.
	llvm::DenseSet<mlir::Type> satisfiedRequirements;
	// The types already reported because their requirements do not hold.
	llvm::DenseSet<mlir::Type> reportedRequirements;

	// The frames of template action functions and those of their copies, as
	// act draft_round -> DraftRound = round<Draft> declares them.
	struct ActionTemplates
	{
		// the name of the function, round, by the name of its frame, Round
		llvm::StringMap<std::string> functions;
		// Round<Draft> to DraftRound
		llvm::DenseMap<mlir::Type, mlir::Type> copies;
		// DraftRound to Round<Draft>
		llvm::DenseMap<mlir::Type, mlir::Type> originals;
		// those as Round<U>, written in other templates before the members of
		// Round<T> were known
		llvm::SmallVector<mlir::Type> withoutMembers;
	};
	ActionTemplates actionTemplates;
  }];
}
#endif
