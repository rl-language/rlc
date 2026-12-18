#ifndef __RLC_INTERFACES__
#define __RLC_INTERFACES__
include "mlir/IR/OpBase.td"

def RLC_Renemable
    : TypeInterface<"Renemable"> {
  let cppNamespace = "::mlir::rlc";

  let description = [{
    a interface to be able to rename alias types, class types and template parameters 
  }];

  let methods = [
    InterfaceMethod<
      /*description=*/"Serializes a type to string as it would be written in a rlc file. Returns null if the renaming fails, that is, the type was already declared or similar",
      /*retTy=*/"mlir::Type",
      /*methodName=*/"rename",
      /*args=*/(ins "llvm::StringRef":$newName),
      /*methodBody=*/""
    >
  ];
}

def RLC_RLCSerializable
    : TypeInterface<"RLCSerializable"> {
  let cppNamespace = "::mlir::rlc";

  let description = [{
    An interface for types that are allowed as elements of LLVM pointer type.
    Such types must have a size.
  }];

  let methods = [
    InterfaceMethod<
      /*description=*/"Serializes a type to string as it would be written in a rlc file.",
      /*retTy=*/"void",
      /*methodName=*/"rlc_serialize",
      /*args=*/(ins "llvm::raw_ostream&":$OS, "const mlir::rlc::SerializationContext &":$context),
      /*methodBody=*/""
    >
  ];
}

class RLC_Interface<string name, list<OpInterface> baseinterface = []> : OpInterface<name, baseinterface> {
    let cppNamespace = "::mlir::rlc";
}

def TypeDeclarer : RLC_Interface<"TypeDeclarer"> {
    let description = [{
        A element of the AST wher the user has declared a type.
        example
        let i : Int
    }];

    let methods = [
        InterfaceMethod<
            "the declaread type",
            "mlir::Type", "getDeclaredType",
            (ins)
        >,
        InterfaceMethod<
            "the optional location in the source code of the declared name",
            "std::optional<mlir::rlc::SourceRangeAttr>", "getDeclarationLocation",
            (ins)
        >,
];
}

def DefinitionUser : RLC_Interface<"DefinitionUser"> {
    let description = [{
        A element of the AST where the user refers to some other element.
        example
        some_function(x, y, z) refers to some_function, x, y, and z
    }];

    let methods = [
        InterfaceMethod<
            "the used operations",
            "llvm::SmallVector<mlir::Operation*, 2>", "getUsedOperations",
            (ins)
        >,
        InterfaceMethod<
            "the used operations",
            "llvm::SmallVector<mlir::Type, 2>", "getUsedTypes",
            (ins)
        >,
];
}

def TypeUser : RLC_Interface<"TypeUser"> {
    let description = [{
        A element of the AST where the user has written a type, or more than one for example in class declarations.
        example
        let i : Int
    }];

    let methods = [
        InterfaceMethod<
            "range in the source file where the type was used. Null if there was no range",
            "llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>", "getShugarizedTypes",
            (ins)
        >,
];
}

def TypeCheckable : RLC_Interface<"TypeCheckable"> {
    let description = [{
		//todo
    }];

    let methods = [
        InterfaceMethod<
            "executes type check.",
            "mlir::LogicalResult", "typeCheck",
            (ins "mlir::rlc::ModuleBuilder&":$builder)
        >,

];
}

def CompileTimeEvaluable : RLC_Interface<"CompileTimeEvaluable"> {
    let description = [{
        An operation that the compiler can execute while it evaluates a call to
        a compile time function. Operations that produce a value store it in the
        evaluator, statements drive the evaluation of their regions through it.
    }];

    let methods = [
        InterfaceMethod<
            "executes the operation during compile time evaluation, emits an error and returns failure if it cannot",
            "mlir::LogicalResult", "evaluate",
            (ins "mlir::rlc::CompileTimeEvaluator&":$evaluator)
        >,
        InterfaceMethod<
            "returns true if this particular operation can be evaluated, checked once when the compile time function is type checked",
            "bool", "isCompileTimeEvaluable",
            (ins), "", [{ return true; }]
        >,
    ];
}

def Serializable : RLC_Interface<"Serializable"> {
    let description = [{
        interface that allows to serialize back into source code
    }];

    let methods = [
        InterfaceMethod<
            "serialization method",
            "void", "serialize",
            (ins "llvm::raw_ostream&":$OS, 
            "mlir::rlc::SerializationContext&":$context)
        >,
    ];
}

def RangeBased : RLC_Interface<"RangeBased"> {
    let description = [{
        The operation spans a large amount of text in the source file that goes beyond simply from the source location of the operation to the source location of the next operation
    }];

    let methods = [
        InterfaceMethod<
            "get the file location where the operation ends",
            "mlir::Location", "getEndLocation",
            (ins )
        >,
    ];
}

def ConstraintsAnalyzable : RLC_Interface<"ConstraintsAnalyzable"> {
    let description = [{
        Operations analyzable by the ConstraintsAnalysis pass
    }];

    let methods = [
        InterfaceMethod<
            "method called when visiting an operation",
            "bool", "constraintsAnalyze",
            (ins "mlir::rlc::ConstraintsLattice*":$currentLattice, 
            "mlir::rlc::ConstraintsAnalysis*":$analysis)
        >,
    ];
}

#endif
