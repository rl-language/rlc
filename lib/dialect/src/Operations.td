include "Types.td"
include "Attrs.td"
include "Enums.td"
include "mlir/IR/RegionKindInterface.td"
include "mlir/IR/SymbolInterfaces.td"
include "mlir/Interfaces/CallInterfaces.td"
include "mlir/Interfaces/ControlFlowInterfaces.td"
include "mlir/Interfaces/SideEffectInterfaces.td"
include "mlir/Interfaces/ViewLikeInterface.td"

class RLC_Dialect<string mnemonic, list<Trait> traits = []> :
    Op<RLC_Dialect, mnemonic, traits>;

// Before type checking, an operand can be a string literal too, as in
// name + "!", which becomes a call to an overload of the operator.
def AnyRLCScalarType : AnyTypeOf<[RLC_BoolType, RLC_IntegerType, RLC_FloatType, RLC_OwningPtrType, RLC_ReferenceType, RLC_StringLiteralType, RLC_Unknown]>;

def RLCIntegerOrUnkownType : AnyTypeOf<[RLC_IntegerType, RLC_Unknown]>;
def RLCArrayOrUnkownType : AnyTypeOf<[RLC_ArrayType, RLC_OwningPtrType, RLC_StringLiteralType, RLC_Unknown]>;
def RLCBoolOrUnkownType : AnyTypeOf<[RLC_BoolType, RLC_Unknown]>;
def RLCPtrOrUnkownType : AnyTypeOf<[RLC_OwningPtrType, RLC_Unknown]>;

def AnyFunctionType : AnyTypeOf<[RLC_Unknown, FunctionType]>;

def RLC_ExpressionStatement : RLC_Dialect<"exp", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "expression.";

  let description = [{
	expression.
  }];

  let regions = (region
  AnyRegion:$body
  );

  let assemblyFormat = [{
	regions	 attr-dict
  }];
}

def RLC_UncheckedTraitDefinition : RLC_Dialect<"unckecked_trait", [DeclareOpInterfaceMethods<TypeCheckable>, NoRegionArguments, NoTerminator, HasOnlyGraphRegion]> {
  let summary = "trait declaration";

  let description = [{
	rappresentation of a trait before the typechecking	
  }];

  let arguments = (ins StrAttr:$name, TypeArrayAttr:$template_parameters);

  let regions = (region
	SizedRegion<1>:$body
  );

  let assemblyFormat = [{
	$name `<`$template_parameters `>` $body attr-dict
  }];

  let extraClassDeclaration = [{
	// the parameters after resolving the types of the values they receive, or an
	// error
	mlir::FailureOr<llvm::SmallVector<mlir::rlc::TemplateParameterType, 4>> convertTemplateParameters(mlir::rlc::RLCTypeConverter& converter);
  }];
}

def RLC_TraitDefinition : RLC_Dialect<"trait", [DeclareOpInterfaceMethods<Serializable>]> {
  let arguments = (ins TypeAttrOf<RLC_TraitMetaType>:$meta_type);

  let results = (outs Variadic<FunctionType>:$result);

  let assemblyFormat = [{
	$meta_type `:` type($result) attr-dict
  }];

  let builders = [
        OpBuilder<(ins "mlir::rlc::TraitMetaType":$metaType), [{
			llvm::SmallVector<mlir::Type, 3> types;
			for (auto& type : metaType.getRequestedFunctionTypes())
				types.push_back(type);
			build($_builder, $_state, types, metaType);
  }]>];
}

def RLC_ShortCircuitingOr : RLC_Dialect<"short_circuiting_or", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "short circuiting and that makes sure right and is not executed if not necessary";

  let results = (outs RLC_BoolType:$result);

  let description = [{
	expression.
  }];

  let regions = (region
      AnyRegion:$lhs,
      AnyRegion:$rhs
  );

  let assemblyFormat = [{
	$lhs $rhs `->` type($result) attr-dict
  }];

   let builders = [
        OpBuilder<(ins ), [{
            mlir::ValueRange val;
            build($_builder, $_state, mlir::rlc::BoolType::get($_builder.getContext()));
    }]>];
}

def RLC_ShortCircuitingAnd : RLC_Dialect<"short_circuiting_and", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "short circuiting and that makes sure right and is not executed if not necessary";

  let results = (outs RLC_BoolType:$result);

  let description = [{
	expression.
  }];

  let regions = (region
      AnyRegion:$lhs,
      AnyRegion:$rhs
  );

  let assemblyFormat = [{
	$lhs $rhs `->` type($result) attr-dict
  }];

   let builders = [
        OpBuilder<(ins ), [{
            mlir::ValueRange val;
            build($_builder, $_state, mlir::rlc::BoolType::get($_builder.getContext()));
    }]>];
}


def RLC_IfStatement : RLC_Dialect<"if", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "if statement.";

  let description = [{
	expression.
  }];

  let regions = (region
  AnyRegion:$condition,
  AnyRegion:$trueBranch,
  AnyRegion:$elseBranch
  );

  let assemblyFormat = [{
	`cond` $condition `true_branch` $trueBranch `false_branch` $elseBranch attr-dict
  }];
}

def RLC_ForFieldStatement : RLC_Dialect<"for_field", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "while.";

  let arguments = (ins StrArrayAttr:$names);

  let description = [{
	expression.
  }];

  let regions = (region
  AnyRegion:$condition,
  AnyRegion:$body
  );

  code extraClassDeclaration = [{
      bool hasFieldNameVariable(); 

      auto getNonFieldNameNames() {
        auto begin = getNames().begin();
        if (hasFieldNameVariable()) {
            begin++; 
        }
        return llvm::make_range(begin, getNames().end());
      }

      auto getNonFieldNameArgs() {
        auto begin = getBody().getArguments().begin();
        if (hasFieldNameVariable()) {
            begin++; 
        }
        return llvm::make_range(begin, getBody().getArguments().end());
      }
  }];

  let assemblyFormat = [{
	`cond` $condition `body` $body attr-dict
  }];
}

def RLC_ForLoopStatement : RLC_Dialect<"for", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "for loop statement.";

  let description = [{
	for loop statement.
  }];

  let regions = (region
  AnyRegion:$range_expression,
  AnyRegion:$body
  );

  let assemblyFormat = [{
	$range_expression `body` $body attr-dict
  }];
}

def RLC_ForLoopVarDeclOp : RLC_Dialect<"for_loop_variable", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "the variable generated by a for loop";

  let arguments = (ins StrAttr:$name);
  let description = [{
        the variable generated by a for loop
  }];

  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	 $name `:` type($result) attr-dict
  }];
}

def RLC_WhileStatement : RLC_Dialect<"while", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]> , DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "while.";

  let description = [{
	while statement.
  }];

  let regions = (region
  AnyRegion:$condition,
  AnyRegion:$body
  );

  let assemblyFormat = [{
	`cond` $condition `body` $body attr-dict
  }];
}

def RLC_ContinueStatement : RLC_Dialect<"continue", [Terminator, DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]> , DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "continue.";

  let description = [{
	expression.
  }];

  let assemblyFormat = [{
	$on_end attr-dict
  }];

  let regions = (region
  AnyRegion:$on_end
  );

}

def RLC_BreakStatement : RLC_Dialect<"break", [Terminator, DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "break.";

  let description = [{
	expression.
  }];

  let assemblyFormat = [{
	$on_end attr-dict
  }];

  let regions = (region
  AnyRegion:$on_end
  );


}

def RLC_ReturnStatement : RLC_Dialect<"return", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, Terminator, DeclareOpInterfaceMethods<TypeCheckable>,  DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "return.";

  let description = [{
	expression.
  }];

  let arguments = (ins TypeAttrOf<AnyType>:$result);

  let regions = (region
  AnyRegion:$body
  );

  let assemblyFormat = [{
	$result $body attr-dict
  }];

}

def RLC_ReturnTypeStatement : RLC_Dialect<"return_type", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, Terminator, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "returns a type from a compile time function.";

  let description = [{
	Terminates a compile time function that returns a type. The returned type
	may depend on the parameters of the function, they are replaced by the
	arguments of the call when the function is evaluated.
  }];

  let arguments = (ins TypeAttrOf<AnyType>:$returned, RLC_ShugarizedTypeAttr:$shugarized_type);

  let assemblyFormat = [{
	$returned $shugarized_type attr-dict
  }];
}

def RLC_StaticPrintOp : RLC_Dialect<"static_print", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "prints a type or a value while the program is compiled.";

  let description = [{
	`static_print(type T)` prints a type and `static_print(expression)` prints
	the value of an expression known at compile time. When it appears in a
	compile time function it prints every time a call is evaluated, otherwise
	it prints once when the enclosing function is type checked. It is removed
	after type checking. When printed_type is missing the body yields the
	expression to print.
  }];

  let arguments = (ins OptionalAttr<TypeAttr>:$printed_type, OptionalAttr<RLC_ShugarizedTypeAttr>:$shugarized_type);
  let regions = (region AnyRegion:$body);

  let assemblyFormat = [{
	($printed_type^)? ($shugarized_type^)? $body attr-dict
  }];
}

def RLC_RequireOp : RLC_Dialect<"require", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>]> {
  let summary = "assumes that what a class asks of its template arguments, or a map of its rules, holds.";

  let description = [{
	Emitted where a class with constrained template parameters is written, as
	`Framed<T>` when it is declared `cls<Widget K> Framed`. Whether a type
	implements a trait depends on functions that are not known yet at that
	point, or on the `T` of a template. Instantiating a template replaces the
	type, and removing a branch that is never taken removes the assumptions in
	it. Those that are left are checked and removed.

	With a trait, required is what a rule of the map gives, as in
	`map to_scene -> Widget`, and must implement it.
  }];

  let arguments = (ins TypeAttrOf<AnyType>:$required, OptionalAttr<StrAttr>:$trait, OptionalAttr<StrAttr>:$map);

  let builders = [OpBuilder<(ins "mlir::Type":$required), [{
	build($_builder, $_state, mlir::TypeAttr::get(required), nullptr, nullptr);
  }]>];

  let assemblyFormat = [{
	$required (`implements` $trait^ `in` $map)? attr-dict
  }];
}

def RLC_TypeExpressionOp : RLC_Dialect<"type_expression", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "a type passed as argument to a compile time function.";

  let description = [{
	Written either as `type Vector<Int>` or as a bare type name. Its result has
	the written type, the compile time function receives that type. It is
	removed after type checking.
  }];

  let arguments = (ins RLC_ShugarizedTypeAttr:$shugarized_type, UnitAttr:$written_with_keyword);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$shugarized_type `:` type($result) attr-dict
  }];
}

def RLC_CompileTimeCallOp : RLC_Dialect<"compile_time_call", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "call to a compile time function that returns a value.";

  let description = [{
	Outside of compile time functions the call is evaluated during type
	checking and its result is stored in value. After type checking it is
	replaced by a constant holding that value.
  }];

  let arguments = (ins StrAttr:$callee_name, Variadic<AnyType>:$args, OptionalAttr<AnyAttr>:$value);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$callee_name `(` $args `)` attr-dict `:` functional-type($args, $result)
  }];
}

def RLC_CompileTimeFunctionOp : RLC_Dialect<"compile_time_fun", [DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "function evaluated by the compiler during type checking.";

  let description = [{
	A function whose parameters or result are types. The parser creates it in
	place of a regular function when the signature mentions `type`. Its body is
	type checked once, with every type parameter treated as a template
	parameter, and is then evaluated by the compiler every time a type is
	written as a call to it. It never reaches code generation: it is erased
	once type checking and formatting are done.

	function_type holds the kinds of the parameters and of the result, where
	rlc.type stands for a type. type_checked is set once the body has been
	type checked.
  }];

  let arguments = (ins StrAttr:$unmangled_name, RLC_FunctionInfoAttr:$info, TypeAttrOf<FunctionType>:$function_type, UnitAttr:$type_checked);

  let regions = (region AnyRegion:$body);

  let assemblyFormat = [{
	$unmangled_name $function_type $info $body attr-dict
  }];

  let extraClassDeclaration = [{
	llvm::SmallVector<llvm::StringRef, 4> getArgNames() {
		llvm::SmallVector<llvm::StringRef, 4> names;
		for (auto arg : getInfo().getArguments())
			names.push_back(arg.getName());
		return names;
	}
  }];
}

def RLC_YieldReference : RLC_Dialect<"yield_reference", [ReturnLike, Terminator, DeclareOpInterfaceMethods<RegionBranchTerminatorOpInterface>]> {
  let summary = "ends statements";

  let arguments = (ins AnyType:$argument);

  let description = [{
	expression.
  }];


  let assemblyFormat = [{
	$argument `:` type($argument) attr-dict
  }];
}

def RLC_Yield : RLC_Dialect<"yield", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, Terminator, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchTerminatorOpInterface, ["getMutableSuccessorOperands", "getSuccessorRegions"]>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<ConstraintsAnalyzable>]> {
  let summary = "ends statements";

  let arguments = (ins Variadic<AnyType>:$arguments);

   let builders = [
        OpBuilder<(ins ), [{
            mlir::ValueRange val;
            build($_builder, $_state, val);
    }]>];

  let description = [{
	expression.
  }];

  let regions = (region
  AnyRegion:$on_end
  );


  let assemblyFormat = [{
	($arguments^ `:` type($arguments))? ( $on_end^ )? attr-dict
  }];
}

def RLC_SetActiveEntryOp : RLC_Dialect<"set_active_entry"> {
  let summary = "sets which is the current option currently active in a alternative type.";

  let description = [{
	sets which is the current option currently active in a alternative type. This should not be exposed to the front end but rather is something needed to implement assign and init of alternative types
  }];

  let arguments = (ins RLC_AlternativeType:$to_set, I64Attr:$new_active);

  let assemblyFormat = [{
	$to_set `:` type($to_set) `,` $new_active attr-dict 
  }];
}

def RLC_UsingTypeOp : RLC_Dialect<"using_type", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "statement list.";

  let description = [{
	expression.
  }];

  let arguments = (ins StrAttr:$name);

  let regions = (region
    AnyRegion:$body
  );

  let assemblyFormat = [{
	$name $body attr-dict 
  }];
}

def RLC_ConstantGlobalOp : RLC_Dialect<"global", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>, DeclareOpInterfaceMethods<TypeUser>, Pure, ConstantLike]> {
  let summary = "constant global array";

  let description = [{
	expression.
  }];

  let hasFolder = 1;
  let arguments = (ins AnyAttr:$values, StrAttr:$name, OptionalAttr<RLC_ShugarizedTypeAttr>:$shugarized_type);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$name $values `->` type($result) (`shugarized_type` `=` $shugarized_type^ )? attr-dict 
  }];

  let builders = [
        OpBuilder<(ins "mlir::Type":$type, "mlir::Attribute":$value, "mlir::StringRef":$name), [{
			build($_builder, $_state, type, value, name, nullptr);
  }]>];

  let extraClassDeclaration = [{
	// const NAME = function(): values holds the name of the function, which is
	// called when the process starts.
	bool isInitializedByCall() {
		return mlir::isa<mlir::FlatSymbolRefAttr>(getValues());
	}
	// false for globals initialized by a call until the type checker has
	// found the type returned by the function.
	bool hasResolvedType() {
		return not mlir::isa<mlir::rlc::UnknownType>(getResult().getType());
	}
	// Globals are constants, and the canonicalizer replaces the location of
	// the constants it moves with an unknown one. The parser also stores the
	// location of the declaration in this attribute, so that the code that
	// initializes the global can point to it.
	static constexpr llvm::StringLiteral declarationLocAttrName =
			"rlc.declaration_loc";
	mlir::Location getDeclarationLoc() {
		if (auto loc = (*this)->getAttrOfType<mlir::LocationAttr>(
						declarationLocAttrName))
			return loc;
		return getLoc();
	}
  }];
}

def RLC_FlatConstantGlobalOp : RLC_Dialect<"flat_global"> {
  let summary = "constant global array";

  let description = [{
	expression.
  }];

  let arguments = (ins TypeAttrOf<AnyType>:$type, AnyAttr:$values, StrAttr:$name);

  let extraClassDeclaration = [{
	// the global is zero initialized and written by a function that runs when
	// the process starts. values holds the mangled name of the function that
	// produces the value.
	bool isInitializedByCall() {
		return mlir::isa<mlir::FlatSymbolRefAttr>(getValues());
	}
  }];

}

def RLC_StringLiteralOp : RLC_Dialect<"string_literal", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant global array";

  let description = [{
	expression.
  }];

  let arguments = (ins StrAttr:$value);
  let results = (outs RLC_StringLiteralType:$result);

  let assemblyFormat = [{
	$value `:` type($result) attr-dict 
  }];

   let builders = [
        OpBuilder<(ins "mlir::StringRef":$value), [{
			build($_builder, $_state, mlir::rlc::StringLiteralType::get($_builder.getContext()), value);
    }]>];
}

def RLC_FormatStringOp : RLC_Dialect<"format_string", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "format string";

  let description = [{
	A multi-line format string. The body declares the string being built,
	appends text and inserted values to it with ordinary statements and yields
	it. Right after type checking it becomes an expression block with the
	same body. `raw` holds the source text of the string without its margin
	and `leader` the character that introduces directives, so that the
	formatter prints the string as written.
  }];

  let arguments = (ins StrAttr:$raw, StrAttr:$leader);
  let results = (outs AnyType:$result);

  let regions = (region
    AnyRegion:$body
  );

  let assemblyFormat = [{
	$leader $raw type($result) $body attr-dict
  }];
}

def RLC_ExpressionBlockOp : RLC_Dialect<"expression_block", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>]> {
  let summary = "an expression computed by statements";

  let description = [{
	An expression whose value is built by the statements of its body. The
	body runs each time the expression is evaluated, where the expression is,
	and yields a value declared in its first block, which becomes the result.
	The result owns that value, as the result of a call does. Format strings
	become expression blocks right after type checking, and lists of values
	that are not primitive types become expression blocks when initializer
	lists are lowered. LowerToCf inlines the body where the expression is.
  }];

  let results = (outs AnyType:$result);

  let regions = (region
    AnyRegion:$body
  );

  let assemblyFormat = [{
	type($result) $body attr-dict
  }];
}

def RLC_InitializerListOp : RLC_Dialect<"initializer_list", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>]> {
  let summary = "statement list.";

  let description = [{
	expression.
  }];

  let results = (outs AnyType:$result);

  let regions = (region
    AnyRegion:$body
  );

  let assemblyFormat = [{
	type($result) $body attr-dict 
  }];
  let hasFolder = 1;
}

def RLC_MakeRefOp : RLC_Dialect<"make_ref"> {
  let summary = "dereference a reference";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$ref);
  let results = (outs RLC_ReferenceType:$result);

  let assemblyFormat = [{
	$ref `:` type($ref) type($result) attr-dict 
  }];

   let builders = [
        OpBuilder<(ins "mlir::Value":$ref), [{
			build($_builder, $_state, mlir::rlc::ReferenceType::get(ref.getContext(), ref.getType()), ref);
    }]>];
}

def RLC_DerefOp : RLC_Dialect<"deref"> {
  let summary = "dereference a reference";

  let description = [{
	expression.
  }];

  let arguments = (ins RLC_ReferenceType:$ref);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$ref `:` type($ref) type($result) attr-dict 
  }];

   let builders = [
        OpBuilder<(ins "mlir::Value":$ref), [{
			build($_builder, $_state, mlir::cast<mlir::rlc::ReferenceType>(ref.getType()).getUnderlying(), ref);
    }]>];
}

def RLC_CopyOp : RLC_Dialect<"copy"> {
  let summary = "statement list.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$to_copy);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$to_copy `:` type($to_copy) type($result) attr-dict 
  }];
}


def RLC_StatementList : RLC_Dialect<"list", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, SymbolTable, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "statement list.";

  let description = [{
	expression.
  }];

  let regions = (region
  AnyRegion:$body
  );

  let assemblyFormat = [{
	$body attr-dict
  }];
}

def RLC_TypeAliasOp : RLC_Dialect<"alias", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<TypeDeclarer>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "statement list.";

  let arguments = (ins StrAttr:$name, TypeAttrOf<AnyType>:$aliased, OptionalAttr<RLC_SourceRangeAttr>:$declared_name_location, OptionalAttr<RLC_ShugarizedTypeAttr>:$shugarized_type);
  let description = [{
	expression.
  }];

  let assemblyFormat = [{
	$name `=` $aliased ( `shugarized` `=` $shugarized_type^ )? (`declared_name_location` `=` $declared_name_location^ )? attr-dict 
  }];

   let builders = [
        OpBuilder<(ins "llvm::StringRef":$name, "mlir::Type":$aliased), [{
			build($_builder, $_state, name, aliased, nullptr, nullptr);
    }]>];
}

def RLC_Reference : RLC_Dialect<"ref"> {
  let summary = "statement list.";

  let arguments = (ins FlatSymbolRefAttr:$referred);
  let description = [{
	expression.
  }];

  let results = (outs AnyType:$result);


  let assemblyFormat = [{
	$referred `:` type($result) attr-dict 
  }];
}

def RLC_MallocOp : RLC_Dialect<"malloc_op", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "implement malloc";

  let description = [{
	implements malloc.
  }];

  let arguments = (ins RLCIntegerOrUnkownType:$size, RLC_ShugarizedTypeAttr:$shugarized_type);

  let results = (outs RLCPtrOrUnkownType:$result);

  let assemblyFormat = [{
	$size type($size) `->` type($result) $shugarized_type attr-dict 
  }];
}

def RLC_EnumDeclarationOp : RLC_Dialect<"enum_declaration_op", [NoTerminator, NoRegionArguments, HasOnlyGraphRegion, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "implement malloc";

  let description = [{
	implements malloc.
  }];

  let arguments = (ins StrAttr:$name, OptionalAttr<RLC_SourceRangeAttr>:$type_location);

  let regions = (region
    AnyRegion:$body
  );

  code extraClassDeclaration = [{
	size_t countFields();
  }];

  let assemblyFormat = [{
	$name $body attr-dict ( `type_location` `=` $type_location^ )?
  }];
}

def RLC_EnumFieldExpressionOp : RLC_Dialect<"enum_field_expression", [NoRegionArguments, HasOnlyGraphRegion, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "implement malloc";

  let description = [{
	 a entry of a enum.
  }];

  let arguments = (ins StrAttr:$name);

  let regions = (region
    AnyRegion:$body
  );

  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$name $body `:` type($result) attr-dict 
  }];
}

def RLC_EnumFieldDeclarationOp : RLC_Dialect<"enum_field_declaration", [NoTerminator, NoRegionArguments, HasOnlyGraphRegion, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "implement malloc";

  let description = [{
	 a entry of a enum.
  }];

  let arguments = (ins StrAttr:$name);

  let regions = (region
  AnyRegion:$body
  );


  let assemblyFormat = [{
	$name $body attr-dict 
  }];
}

def RLC_EnumUse : RLC_Dialect<"enum_use", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "implement malloc";

  let description = [{
	implements malloc.
  }];


  let arguments = (ins I64Attr:$enum_value, OptionalAttr<StrAttr>:$user_written_enum);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$enum_value ( $user_written_enum^ )? `->` type($result) attr-dict 
  }];
}


def RLC_IsAlternativeTypeOp : RLC_Dialect<"is_alternative_type", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "is alternative type";

  let description = [{
	returns true if the underlying type is a alternative type.
  }];


  let arguments = (ins AnyType:$input);
  let results = (outs RLC_BoolType:$result);

  let assemblyFormat = [{
	$input  `:` type($input) `->` type($result) attr-dict 
  }];

   let builders = [
        OpBuilder<(ins "mlir::Value":$expression), [{
			build($_builder, $_state, mlir::rlc::BoolType::get($_builder.getContext()), expression);
    }]>];
}

def RLC_UncheckedEnumUse : RLC_Dialect<"unchecked_enum_use"> {
  let summary = "implement malloc";

  let description = [{
	implements malloc.
  }];


  let arguments = (ins StrAttr:$enum_name, StrAttr:$enum_value);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$enum_name $enum_value `->` type($result) attr-dict 
  }];
}

def RLC_FreeOp : RLC_Dialect<"free_op", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "implement malloc";

  let description = [{
	implements malloc.
  }];


  let arguments = (ins RLCPtrOrUnkownType:$argument);

  let assemblyFormat = [{
	$argument `:` type($argument) attr-dict 
  }];
}

def RLC_UncheckedIsOp : RLC_Dialect<"UncheckedIsOp", [DeclareOpInterfaceMethods<TypeCheckable>,  DeclareOpInterfaceMethods<TypeUser>]> {
  let summary = "implement is operator";

  let description = [{
	implements is operator.
  }];

  let arguments = (ins AnyType:$expression, TypeAttrOf<AnyType>:$type_or_trait, RLC_ShugarizedTypeAttr:$shugarized_type);

  let results = (outs RLC_BoolType:$result);

  let assemblyFormat = [{
	$expression $type_or_trait type($expression) `->` type($result) $shugarized_type attr-dict 
  }];

   let builders = [
        OpBuilder<(ins "mlir::Value":$expression, "mlir::Type":$type, "mlir::rlc::ShugarizedTypeAttr":$shugarized_type), [{
			build($_builder, $_state, mlir::rlc::BoolType::get($_builder.getContext()), expression,type, shugarized_type);
    }]>];
}

def RLC_IsOp : RLC_Dialect<"IsOp", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "implement is operator";

  let description = [{
	implements is operator.
  }];

  let arguments = (ins AnyType:$expression, TypeAttrOf<AnyType>:$type_or_trait, OptionalAttr<RLC_ShugarizedTypeAttr>:$shugarized_type);

  let results = (outs RLC_BoolType:$result);

  let assemblyFormat = [{
	$expression  $type_or_trait  `:` type($expression) `->` type($result) (`shugarized_type` `=` $shugarized_type^ )? attr-dict 
  }];

   let builders = [
        OpBuilder<(ins "mlir::Value":$expression, "mlir::Type":$type, "mlir::rlc::ShugarizedTypeAttr":$shugarized_type), [{
			build($_builder, $_state, mlir::rlc::BoolType::get($_builder.getContext()), expression,type, shugarized_type);
    }]>, 
        OpBuilder<(ins "mlir::Value":$expression, "mlir::Type":$type), [{
			build($_builder, $_state, mlir::rlc::BoolType::get($_builder.getContext()), expression, type, nullptr);
    }]>

];
}

def RLC_UninitializedConstruct  : RLC_Dialect<"uninit_construct"> {
  let summary = "statement list.";

  let description = [{
	expression.
  }];

  let results = (outs AnyType:$result);


  let assemblyFormat = [{
	type($result) attr-dict 
  }];
}

def RLC_SubActionInfo : RLC_Dialect<"subaction_info", [NoTerminator, NoRegionArguments, DeclareOpInterfaceMethods<Serializable> ]> {

  let arguments = (ins TypeArrayAttr:$types, BoolAttr:$run_once, BoolAttr:$declares_var);

  let assemblyFormat = [{
	$types $body $run_once $declares_var $arguments $forwarded_args attr-dict 
  }];


  let regions = (region
    AnyRegion:$arguments,
    AnyRegion:$forwarded_args,
    AnyRegion:$body
  );
}

def RLC_SubActionStatement : RLC_Dialect<"subaction", [DeclareOpInterfaceMethods<Serializable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>]> {
  let summary = "subaction.";

  let arguments = (ins DefaultValuedAttr<StrAttr, "\"\"">:$name, BoolAttr:$run_once);
  let description = [{
	subaction.
  }];

  let regions = (region
    AnyRegion:$body,
    AnyRegion:$forwarded_args
  );

  let assemblyFormat = [{
	( $name^ `=` )? $forwarded_args $body attr-dict 
  }];

    let extraClassDeclaration = [{
	
	size_t forwardedArgsCount();
	
	}];
}

def RLC_VarNameOp : RLC_Dialect<"var_name"> {
  let summary = "contains the name of a value so that it can be used for debugging purposed.";

  let arguments = (ins AnyType:$value, StrAttr:$name);
  let description = [{
        debug info for a variable
  }];


  let assemblyFormat = [{
	 $name $value `:` type($value) attr-dict
  }];
}

def RLC_DeclarationStatement : RLC_Dialect<"decl", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>,DeclareOpInterfaceMethods<Serializable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>]> {
  let summary = "statement list.";

  let arguments = (ins StrAttr:$sym_name);
  let description = [{
	expression.
  }];

  let results = (outs AnyType:$result);

  let regions = (region
  AnyRegion:$body
  );

  code extraClassDeclaration = [{
	bool isReference();
  }];

  let assemblyFormat = [{
	$sym_name `:` type($result) $body attr-dict
  }];
}


class RLC_FunctionBase<string mnemonic> :
RLC_Dialect<mnemonic, [CallableOpInterface, AutomaticAllocationScope, TypeCheckable, DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> {

  let arguments = (ins StrAttr:$unmangled_name, RLC_FunctionInfoAttr:$info);
  let description = [{
	expression.
  }];

  let results = (outs FunctionType:$result);


  let regions = (region
  AnyRegion:$body, AnyRegion:$precondition
  );

   let builders = [
        OpBuilder<(ins "StringRef":$name, "FunctionType":$type, "mlir::rlc::FunctionInfoAttr":$info), [{
			build($_builder, $_state, type, name, info);
    }]>];

  let assemblyFormat = [{
	$unmangled_name type($result) $info $precondition $body attr-dict 
  }];
    code extraBaseClassDeclaration = [{

        Region *getCallableRegion() {
            return isDeclaration() ? nullptr : &getBody();
        }

        void setArgAttrsAttr(mlir::ArrayAttr attr) {
        }
        void setResAttrsAttr(mlir::ArrayAttr attr) {
        }
        mlir::ArrayAttr removeArgAttrsAttr() {
            return nullptr;
        }
        mlir::ArrayAttr removeResAttrsAttr() {
            return nullptr;
        }

        mlir::ArrayAttr getArgAttrsAttr() {
            llvm::SmallVector<mlir::Attribute, 4> attrs;
            for (auto type : getArgumentTypes())
                attrs.push_back(mlir::ArrayAttr::get(getContext(), {}));
            return mlir::ArrayAttr::get(getContext(), attrs);
        }

        mlir::ArrayAttr getResAttrsAttr() {
            llvm::SmallVector<mlir::Attribute, 4> attrs;
            for (auto type : getResultTypes())
                attrs.push_back(mlir::ArrayAttr::get(getContext(), {}));
            return mlir::ArrayAttr::get(getContext(), attrs);
        }


		std::string getMangledName() {
			return rlc::mangledName(getUnmangledName(), getIsMemberFunction(), getType());
		}

		std::string getCanFunctionMangledName() {
			return rlc::mangledName("can_" + getUnmangledName().str(), getIsMemberFunction(), mlir::FunctionType::get(getContext(), getFunctionType().getInputs(), {mlir::rlc::BoolType::get(getContext())}));
		}

		mlir::FunctionType getType() {
			return mlir::cast<mlir::FunctionType>(getResult().getType());
		}

		mlir::FunctionType getFunctionType() {
			return mlir::cast<mlir::FunctionType>(getResult().getType());
		}
	
		mlir::Region::BlockListType& getBlocks() {
			return getBody().getBlocks();
		}	

        ArrayRef<Type> getCallableResults() {
            return getType().getResults();
		}

        ArrayRef<Type> getArgumentTypes() {
            return getType().getInputs();
        }

        /// Returns the result types of this function.
        ArrayRef<Type> getResultTypes() {
            return getType().getResults();
        }

		/// Returns the argument attributes for all callable region arguments or
		/// null if there are none.
		ArrayAttr getCallableArgAttrs() {
		  return nullptr;
		}

		/// Returns the result attributes for all callable region results or
		/// null if there are none.
		ArrayAttr getCallableResAttrs() {
		  return nullptr;
		}


		bool isInternal() {
			return getUnmangledName().starts_with("_") or (*this)->hasAttr(hiddenAttrName);
		}

        llvm::SmallVector<llvm::StringRef, 4> getArgNames() {
            llvm::SmallVector<llvm::StringRef, 4> names;
            for (auto arg : getInfo().getArguments()) 
                names.push_back(arg.getName());
            return names;
        }

        bool isDeclaration() {
            return getBody().empty();
        }
	
		mlir::LogicalResult addToSymbolTable(mlir::rlc::SymbolTable<mlir::Value>& table) {
			for (const auto& [field, argument] : llvm::zip(getInfo().getArguments(), llvm::make_range(this->args_begin(), this->args_end()))) {
				table.add(field.getName().str(), argument);
			}
			return mlir::success();
		}

		mlir::LogicalResult typeCheck(
				mlir::rlc::ModuleBuilder& builder)
		{

			for (auto* region : {&getBody(), &getPrecondition()}) {
				auto _  = builder.addSymbolTable();
				if (region->empty())
					continue;

				llvm::SmallVector<mlir::Operation*, 4>  ops;
				for (auto& operation : region->getOps())
					ops.push_back(&operation);

				for (const auto& [operand, field]: llvm::zip(region->front().getArguments(), getInfo().getArguments()))
				{
					auto converted = builder.getConverter().convertType(operand.getType());
                     
					if (not converted ){
						getOperation()->emitRemark("in of argument of function");
					}
					operand.setType(converted);
					builder.getSymbolTable().add(field.getName().str(), operand);
				}
				for (auto* operation : ops)
					if (mlir::rlc::typeCheck(*operation, builder)
							.failed())
						return mlir::failure();
			}

			return mlir::success();
		}

		Block::args_iterator args_begin() {
			return getBody().front().args_begin();
		}

		Block::args_iterator args_end() {
			return getBody().front().args_end();
		}


    }];
}

def RLC_FlatFunctionOp : RLC_FunctionBase<"flat_fun"> {
  let summary = "function.";
  let arguments = (ins StrAttr:$unmangled_name, RLC_FunctionInfoAttr:$info, BoolAttr:$is_member_function);
  let extraClassDeclaration = extraBaseClassDeclaration;

   let builders = [
        OpBuilder<(ins "StringRef":$name, "FunctionType":$type, "mlir::rlc::FunctionInfoAttr":$info, "bool":$isMemberFunction), [{
			build($_builder, $_state, type, name, info, isMemberFunction);
    }]>];
}


def RLC_FunctionOp : RLC_FunctionBase<"fun"> {
  let summary = "function.";
  let arguments = (ins StrAttr:$unmangled_name, RLC_FunctionInfoAttr:$info, BoolAttr:$is_member_function , DefaultValuedAttr<TypeArrayAttr, "{}">:$template_parameters);
  let extraClassDeclaration = extraBaseClassDeclaration # [{
	mlir::LogicalResult typeCheckFunctionDeclaration(
		mlir::IRRewriter& rewriter,
		mlir::rlc::RLCTypeConverter& converter);
    mlir::LogicalResult isTemplate(); 
	// false until typeCheckFunctionDeclaration has resolved the names of the
	// types used in the signature.
	bool hasResolvedSignature();
  }];

   let builders = [
        OpBuilder<(ins "StringRef":$name, "FunctionType":$type, "rlc::FunctionInfoAttr":$info, "bool":$isMemberFunction, CArg<"mlir::TypeRange", "{}">:$templateParameters), [{
			build($_builder, $_state, type, name, info, isMemberFunction ,$_builder.getTypeArrayAttr(templateParameters));
    }]>];

  let assemblyFormat = [{
	$unmangled_name( $template_parameters^ )? type($result) $info $precondition $body attr-dict 
  }];
}

def RLC_ActionFunction : RLC_FunctionBase<"action_fun"> {
  let summary = "function.";
  let results = (outs FunctionType:$result, AnyFunctionType:$is_done_function, Variadic<FunctionType>:$actions);
  let assemblyFormat = [{
	$unmangled_name type($result) type($actions) type($is_done_function) $info $precondition $body attr-dict 
  }];
    let extraClassDeclaration = extraBaseClassDeclaration # [{
        std::pair<ActionFrameContent, ActionFrameContent>  getFrameLists();

		size_t getSubActionsSize() {
			return getActions().size();
		}

		mlir::FunctionType getSubActionType(size_t index) {
			return mlir::cast<mlir::FunctionType>(getActions().getTypes()[index]);
		}

		mlir::FunctionType getIsDoneFunctionType() {
			return mlir::cast<mlir::FunctionType>(getIsDoneFunction().getType());
		}

        bool getIsMemberFunction() {
          return false;
        }

		mlir::FunctionType getMainActionType() {
			return mlir::cast<mlir::FunctionType>(getResult().getType());
		}
		mlir::rlc::ClassType getClassType() {
			return mlir::cast<mlir::rlc::ClassType>(getMainActionType().getResult(0));
		}
	}];

}

def RLC_ActionTemplate : RLC_Dialect<"action_template", [NoRegionArguments, NoTerminator, HasOnlyGraphRegion, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "an action function with template parameters";

  let description = [{
	act<T> round(frm T phase) -> Round: ...

	It holds the function as it was written, which is type checked once with its
	parameters unknown. What runs are its copies, one for each ActionInstance,
	which are ordinary action functions. It is erased once every check is done.
  }];

  let arguments = (ins TypeArrayAttr:$template_parameters);

  let regions = (region
	SizedRegion<1>:$body
  );

  let assemblyFormat = [{
	`<`$template_parameters `>` $body attr-dict
  }];

  let extraClassDeclaration = [{
	mlir::rlc::ActionFunction getFunction() {
		return *getBody().getOps<mlir::rlc::ActionFunction>().begin();
	}
  }];
}

def RLC_ActionInstance : RLC_Dialect<"action_instance", [DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "the declaration of the copy of a template action function";

  let description = [{
	act draft_round -> DraftRound = round<Draft>
  }];

  let arguments = (ins StrAttr:$name, StrAttr:$frame_name, StrAttr:$template_name, TypedArrayAttrBase<RLC_ShugarizedTypeAttr, "template arguments">:$template_arguments, OptionalAttr<RLC_SourceRangeAttr>:$name_location, OptionalAttr<RLC_SourceRangeAttr>:$frame_location, OptionalAttr<RLC_SourceRangeAttr>:$template_location);

  let assemblyFormat = [{
	$name $frame_name `=` $template_name $template_arguments attr-dict
  }];
}

def RLC_ArrayCallOp : RLC_Dialect<"array_call",
    [CallOpInterface,
    DeclareOpInterfaceMethods<SymbolUserOpInterface>,
	DeclareOpInterfaceMethods<TypeCheckable>
    ]>
{
    let summary = "Invoke operation on each element of array .";

    let arguments = (ins AnyFunctionType:$callee, Variadic<RLC_ArrayType>:$args);
    let results = (outs Variadic<RLC_ArrayType>);

    let assemblyFormat = [{
        $callee `:` type($callee) `(` $args `)` attr-dict `:` functional-type($args, results)
    }];

    let builders = [
        OpBuilder<(ins "Value":$callee, CArg<"mlir::ValueRange", "{}">:$args), [{
			auto calleeType = callee.getType();
			auto functionType = mlir::cast<FunctionType>(calleeType);
			auto argumentSize = mlir::cast<ArrayType>(args.front().getType()).getSize();
			if (functionType.getResults().size() == 0 or functionType.getResults().front() == VoidType::get($_builder.getContext()))
				build($_builder, $_state, mlir::TypeRange(), callee, args);
			else
			{
				mlir::Type resType = functionType.getResults().front();
				if (auto casted = mlir::dyn_cast<mlir::rlc::ReferenceType>(resType))
					resType = casted.getUnderlying();
				resType = mlir::rlc::ArrayType::get($_builder.getContext(), resType, argumentSize);
				build($_builder, $_state, resType, callee, args);
			}
        }]>    
	];

    let extraClassDeclaration = [{
        //===------------------------------------------------------------------===//
        // CallOpInterface
        //===------------------------------------------------------------------===//


        void setArgAttrsAttr(mlir::ArrayAttr attr) {
        }
        void setResAttrsAttr(mlir::ArrayAttr attr) {
        }
        mlir::ArrayAttr removeArgAttrsAttr() {
            return nullptr;
        }
        mlir::ArrayAttr removeResAttrsAttr() {
            return nullptr;
        }

        mlir::ArrayAttr getArgAttrsAttr() {
            llvm::SmallVector<mlir::Attribute, 4> attrs;
            for (auto type : getArgOperands())
                attrs.push_back(mlir::ArrayAttr::get(getContext(), {}));
            return mlir::ArrayAttr::get(getContext(), attrs);
        }

        mlir::ArrayAttr getResAttrsAttr() {
            llvm::SmallVector<mlir::Attribute, 4> attrs;
            for (auto type : getResultTypes())
                attrs.push_back(mlir::ArrayAttr::get(getContext(), {}));
            return mlir::ArrayAttr::get(getContext(), attrs);
        }

		mlir::FunctionType getCalleeType() {
			return mlir::cast<mlir::FunctionType>(getCallee().getType());
		}

        MutableOperandRange getArgOperandsMutable() {
            return MutableOperandRange(*this, 1, getArgs().size() );
        }

        /// Get the argument operands to the called function.
        operand_range getArgOperands() {
            return { arg_operand_begin(), arg_operand_end() };
        }

        operand_iterator arg_operand_begin() {
            return operand_begin() + 1;
        }

        operand_iterator arg_operand_end() {
            return operand_end();
        }

        /// Return the callee of this operation.
        mlir::CallInterfaceCallable getCallableForCallee() {
            return getCallee();
        }
		/// Set the callee for this operation.
		void setCalleeFromCallable(CallInterfaceCallable callee) {
		  (*this)->setOperand(0, callee.get<mlir::Value>());
		}
    }];
}

def RLC_CallOp : RLC_Dialect<"call",
    [CallOpInterface,
    DeclareOpInterfaceMethods<SymbolUserOpInterface>,
	DeclareOpInterfaceMethods<TypeCheckable>,
    DeclareOpInterfaceMethods<Serializable>,
    DeclareOpInterfaceMethods<DefinitionUser>,
    DeclareOpInterfaceMethods<TypeUser>
    ]>
{

    let summary = "Call operation.";

	// written_template_arguments holds the ShugarizedTypeAttr of Int in f<Int>(x)
    let arguments = (ins AnyFunctionType:$callee, BoolAttr:$is_member_call, Variadic<AnyType>:$args, OptionalAttr<ArrayAttr>:$written_template_arguments);
    let results = (outs Variadic<AnyType>);

    let assemblyFormat = [{
        $callee `:` type($callee) `(` $args `)` attr-dict  `:` functional-type($args, results)
    }];

    let builders = [
        OpBuilder<(ins "Value":$callee, "bool":$is_member_call, CArg<"mlir::ValueRange", "{}">:$args), [{
			auto calleeType = callee.getType();
			auto functionType = mlir::cast<FunctionType>(calleeType);
			if (functionType.getResults().size() == 0 or functionType.getResults().front() == VoidType::get($_builder.getContext()))
				build($_builder, $_state, mlir::TypeRange(), callee, is_member_call, args);
			else
			{

				mlir::Type resType = functionType.getResults().front();
				if (auto casted = mlir::dyn_cast<mlir::rlc::ReferenceType>(resType))
					resType = casted.getUnderlying();
				build($_builder, $_state, mlir::TypeRange(resType), callee, is_member_call, args);
			}
        }]>,
        OpBuilder<(ins "mlir::TypeRange":$types, "Value":$callee, "bool":$is_member_call, "mlir::ValueRange":$args), [{
			build($_builder, $_state, types, callee, is_member_call, args, mlir::ArrayAttr());
        }]>
	];

    let extraClassDeclaration = [{
        //===------------------------------------------------------------------===//
        // CallOpInterface
        //===------------------------------------------------------------------===//

		mlir::FunctionType getCalleeType() {
			return mlir::cast<mlir::FunctionType>(getCallee().getType());
		}

        void setArgAttrsAttr(mlir::ArrayAttr attr) {
        }
        void setResAttrsAttr(mlir::ArrayAttr attr) {
        }
        mlir::ArrayAttr removeArgAttrsAttr() {
            return nullptr;
        }
        mlir::ArrayAttr removeResAttrsAttr() {
            return nullptr;
        }

        mlir::ArrayAttr getArgAttrsAttr() {
            llvm::SmallVector<mlir::Attribute, 4> attrs;
            for (auto type : getArgOperands())
                attrs.push_back(mlir::ArrayAttr::get(getContext(), {}));
            return mlir::ArrayAttr::get(getContext(), attrs);
        }

        mlir::ArrayAttr getResAttrsAttr() {
            llvm::SmallVector<mlir::Attribute, 4> attrs;
            for (auto type : getResultTypes())
                attrs.push_back(mlir::ArrayAttr::get(getContext(), {}));
            return mlir::ArrayAttr::get(getContext(), attrs);
        }

        /// Get the argument operands to the called function.
        operand_range getArgOperands() {
            return { arg_operand_begin(), arg_operand_end() };
        }

        MutableOperandRange getArgOperandsMutable() {
            return MutableOperandRange(*this, 1, getArgs().size() );
        }

        operand_iterator arg_operand_begin() {
            return operand_begin() + 1;
        }

        operand_iterator arg_operand_end() {
            return operand_end();
        }

        /// Return the callee of this operation.
        mlir::CallInterfaceCallable getCallableForCallee() {
            return getCallee();
        }
		/// Set the callee for this operation.
		void setCalleeFromCallable(CallInterfaceCallable callee) {
		  (*this)->setOperand(0, callee.get<mlir::Value>());
		}
    }];
}


def RLC_ActionStatement : RLC_Dialect<"action", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>, DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "statement list.";

  let arguments = (ins StrAttr:$name, RLC_FunctionInfoAttr:$info, I64Attr:$id, I64Attr:$resumption_point);
  let description = [{
	expression.
  }];
  let results = (outs Variadic<AnyType>:$results);


  let regions = (region AnyRegion:$precondition);

  let assemblyFormat = [{
	$name $info $precondition attr-dict `:` type($results)
  }];

   let builders = [
        OpBuilder<(ins "TypeRange":$results, "StringRef":$name, "mlir::rlc::FunctionInfoAttr":$info), [{
            build($_builder, $_state, results, name, info, -1, -1);
    }]>];

  let extraClassDeclaration = [{
      llvm::SmallVector<llvm::StringRef, 4> getDeclaredNames() {
        llvm::SmallVector<llvm::StringRef, 4> names;
        for (auto args : getInfo().getArguments()) {
            names.push_back(args.getName());
        }

        return names;
      }
  }];
}

def RLC_Import : RLC_Dialect<"import", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {

  let arguments = (ins StrAttr:$text);

  let assemblyFormat = [{
	$text attr-dict
  }];
}

def RLC_Comment : RLC_Dialect<"comment", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {

  let arguments = (ins StrAttr:$text);

  let assemblyFormat = [{
	$text attr-dict
  }];
}

def RLC_IntegerLiteralUse : RLC_Dialect<"integer_literal_use", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {

  let arguments = (ins TypeAttrOf<AnyType>:$input_type);
  let results = (outs RLC_IntegerType:$result);

  let assemblyFormat = [{
	$input_type `:` type($result) attr-dict
  }];
}

def RLC_ValueLiteralUse : RLC_Dialect<"value_literal_use", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "the value received by a value template parameter";
  let description = [{
    The name of a template parameter such as Text T used as a value. Its
    input type is the parameter, replaced by the ValueLiteralType of the
    argument when the template is instantiated. Int parameters use
    IntegerLiteralUse. The callee of F(args), where F is a Function parameter,
    is one too, and becomes the function when the template is instantiated.
  }];

  let arguments = (ins TypeAttrOf<AnyType>:$input_type);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$input_type `:` type($result) attr-dict
  }];

  let extraClassDeclaration = [{
	// The function that a Function parameter stands for, once it is known.
	// Emits an error and returns null if it cannot be called with these types.
	mlir::rlc::FunctionOp getReferencedFunction(
			mlir::Type inputType, mlir::TypeRange arguments);
  }];
}

def RLC_Constant : RLC_Dialect<"constant", [DeclareOpInterfaceMethods<CompileTimeEvaluable, ["isCompileTimeEvaluable"]>, DeclareOpInterfaceMethods<TypeCheckable>, ConstantLike, Pure, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyAttrOf<[I8Attr, I64Attr, F64Attr, BoolAttr, ArrayAttr]>:$value, DefaultValuedAttr<StrAttr, "\"\"">:$constant_as_written);
  let results = (outs AnyType:$result);

   let builders = [
        OpBuilder<(ins "double":$value, CArg<"llvm::StringRef", "\"\"">:$constantAsWritten), [{
            build($_builder, $_state, FloatType::get($_builder.getContext()), $_builder.getF64FloatAttr(value), constantAsWritten);
    }]>,OpBuilder<(ins "bool":$value, CArg<"llvm::StringRef", "\"\"">:$constantAsWritten), [{
            build($_builder, $_state, BoolType::get($_builder.getContext()),  $_builder.getBoolAttr(value), constantAsWritten);
    }]>,OpBuilder<(ins "std::int64_t":$value, CArg<"llvm::StringRef", "\"\"">:$constantAsWritten), [{
            build($_builder, $_state, IntegerType::getInt64($_builder.getContext()), $_builder.getI64IntegerAttr(value), constantAsWritten);
    }]>,OpBuilder<(ins "std::int8_t":$value, CArg<"llvm::StringRef", "\"\"">:$constantAsWritten), [{
            build($_builder, $_state, IntegerType::getInt8($_builder.getContext()), $_builder.getI8IntegerAttr(value), constantAsWritten);
    }]>

	];

  let assemblyFormat = [{
	$value type($result) attr-dict
  }];

  let hasFolder = 1;
}



def RLC_MemberAccess : RLC_Dialect<"member_access", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>, DeclareOpInterfaceMethods<DefinitionUser>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$value, I64Attr:$member_index);
  let results = (outs AnyType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$value, "std::int64_t":$fieldIndex), [{
			auto index = $_builder.getI64IntegerAttr(fieldIndex);
			auto real_type = mlir::cast<ClassType>(value.getType());
			auto resType = real_type.getMembers()[fieldIndex].getType();
            build($_builder, $_state, resType, value, index);
    }]>];

  let assemblyFormat = [{
	$value `:` type($value) `,` $member_index `:` type($result) attr-dict 
  }];
}

def RLC_ArrayAccess : RLC_Dialect<"array_access", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$value, AnyType:$member_index);
  let results = (outs AnyType:$result);

  let builders = [
		OpBuilder<(ins "mlir::Value":$value, "mlir::Value":$fieldIndex), [{
			if (auto real_type = mlir::dyn_cast<ArrayType>(value.getType())) {
				auto resType = real_type.getUnderlying();
				build($_builder, $_state, resType, value, fieldIndex);
			} else if (auto real_type = mlir::dyn_cast<OwningPtrType>(value.getType())) {
				auto resType = real_type.getUnderlying();
				build($_builder, $_state, resType, value, fieldIndex);
			} else if (auto real_type = mlir::dyn_cast<StringLiteralType>(value.getType())) {
				auto resType = mlir::rlc::IntegerType::getInt8(real_type.getContext()); 
				build($_builder, $_state, resType, value, fieldIndex);
			} else 
			abort();
    }]>];

  let assemblyFormat = [{
	`(` $value `:` type($value) `,` $member_index  `:` type($member_index) `)` `:` type($result) attr-dict 
  }];
}

def RLC_ExplicitConstructOp : RLC_Dialect<"explicit_construct", [DeclareOpInterfaceMethods<ArgAndResultAttrsOpInterface>, DeclareOpInterfaceMethods<CallOpInterface>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins FunctionType:$initializer);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
		$initializer `:` type($initializer) `->` type($result) attr-dict
  }];




  let builders = [
		OpBuilder<(ins "mlir::Value":$initializer), [{
            build($_builder, $_state, mlir::cast<mlir::FunctionType>(initializer.getType()).getInput(0), initializer);
    }]>];

}

def RLC_DestroyOp : RLC_Dialect<"destroy", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$value);

  let assemblyFormat = [{
		$value `:` type($value) attr-dict
  }];
}

def RLC_InplaceInitializeOp : RLC_Dialect<"inplace_initialize", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$value);

  let assemblyFormat = [{
		$value `:` type($value) attr-dict
  }];
}

def RLC_ConstructOp : RLC_Dialect<"construct", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<TypeUser>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins OptionalAttr<RLC_ShugarizedTypeAttr>:$shugarized_type);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
		type($result) ( `shugarized_type` `:` $shugarized_type^ )? attr-dict
  }];

   let builders = [
        OpBuilder<(ins "mlir::Type":$type), [{
			build($_builder, $_state, type, nullptr);
    }]>];

}

class RLC_BinaryBitwiseOp<string mnemonic, list<OpInterface> CA_Interface=[DeclareOpInterfaceMethods<Serializable>]> : RLC_Dialect<mnemonic, [TypeCheckable]#CA_Interface> {

    let extraClassDeclaration = [{
	
	  mlir::LogicalResult typeCheck(
              mlir::rlc::ModuleBuilder& builder) {
	      auto deducedTypeLHS = builder.getConverter().convertType(getLhs().getType());
	      auto deducedTypeRHS = builder.getConverter().convertType(getRhs().getType());
          if (not deducedTypeLHS or not mlir::isa<mlir::rlc::IntegerType>(deducedTypeLHS)) {
            
		    return logError(
				getOperation(),
				"Bitwise operation requires integer left operand");
          }

          if (not deducedTypeRHS or not mlir::isa<mlir::rlc::IntegerType>(deducedTypeRHS)) {
            
		    return logError(
				getOperation(),
				"Bitwis operation requires integer right operand");
          }

        getResult().setType(deducedTypeLHS);
        return mlir::success();
      }
	}];

    let arguments = (ins RLCIntegerOrUnkownType:$lhs, RLCIntegerOrUnkownType:$rhs);
    let results = (outs RLCIntegerOrUnkownType:$result);

    let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, lhs.getType(), lhs, rhs);
      }]>];

    let assemblyFormat = [{
	  $rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
    }];
}

def RLC_BitOrOp : RLC_BinaryBitwiseOp<"bit_or"> {}
def RLC_BitAndOp : RLC_BinaryBitwiseOp<"bit_and"> {}
def RLC_BitXorOp : RLC_BinaryBitwiseOp<"bit_xor"> {}
def RLC_LeftShiftOp : RLC_BinaryBitwiseOp<"left_shift"> {}
def RLC_RightShiftOp : RLC_BinaryBitwiseOp<"right_shift"> {}

def RLC_BitNotOp : RLC_Dialect<"bit_not", [TypeCheckable, DeclareOpInterfaceMethods<Serializable>]> {

    let extraClassDeclaration = [{
	
	  mlir::LogicalResult typeCheck(
              mlir::rlc::ModuleBuilder& builder) {
	      auto deducedType = builder.getConverter().convertType(getUnderlying().getType());
          if (not mlir::isa<mlir::rlc::IntegerType>(deducedType)) {
            
		    return logError(
				getOperation(),
				"Bitwise not requires integer operand");
          }

        getResult().setType(deducedType);
        return mlir::success();
      }
	}];

    let arguments = (ins RLCIntegerOrUnkownType:$underlying);
    let results = (outs RLCIntegerOrUnkownType:$result);

    let builders = [
        OpBuilder<(ins "mlir::Value":$underlying), [{
            build($_builder, $_state, underlying.getType(), underlying);
      }]>];

    let assemblyFormat = [{
	  $underlying`:` type($underlying) type($result) attr-dict
    }];
}

class RLC_InternalOp<string mnemonic, list<OpInterface> CA_Interface=[]> : RLC_Dialect<mnemonic, [TypeCheckable, DeclareOpInterfaceMethods<Serializable>, DeclareOpInterfaceMethods<CompileTimeEvaluable>]#CA_Interface> {

    let extraClassDeclaration = [{

	llvm::StringRef getInfixSyntax();
	
	mlir::LogicalResult typeCheck(
			mlir::rlc::ModuleBuilder& builder)
	{
		llvm::SmallVector<mlir::Type> acceptable;
		acceptable.push_back(mlir::rlc::IntegerType::getInt64(this->getContext()));
		acceptable.push_back(mlir::rlc::IntegerType::getInt8(this->getContext()));
		acceptable.push_back(mlir::rlc::BoolType::get(this->getContext()));
		acceptable.push_back(mlir::rlc::FloatType::get(this->getContext()));
		return mlir::rlc::detail::typeCheckInteralOp(*this, builder, acceptable);
	}

	
	}];
}

class RLC_RelationalOp<string mnemonic> : RLC_Dialect<mnemonic, [TypeCheckable, DeclareOpInterfaceMethods<Serializable>, DeclareOpInterfaceMethods<CompileTimeEvaluable>]> {

    let extraClassDeclaration = [{

	llvm::StringRef getInfixSyntax();
	
	mlir::LogicalResult typeCheck(
			mlir::rlc::ModuleBuilder& builder)
	{
		llvm::SmallVector<mlir::Type> acceptable;
        if (mlir::isa<mlir::rlc::OwningPtrType>(getLhs().getType())) {
		    acceptable.push_back(getLhs().getType());
        }
        else {
		    acceptable.push_back(mlir::rlc::IntegerType::getInt64(this->getContext()));
		    acceptable.push_back(mlir::rlc::IntegerType::getInt8(this->getContext()));
		    acceptable.push_back(mlir::rlc::BoolType::get(this->getContext()));
		    acceptable.push_back(mlir::rlc::FloatType::get(this->getContext()));
        }
        // compile time functions compare the names of fields
        if (mlir::rlc::detail::isInsideCompileTimeFunction(getOperation()) and
                (getInfixSyntax() == " == " or getInfixSyntax() == " != "))
		    acceptable.push_back(mlir::rlc::StringLiteralType::get(this->getContext()));

		return mlir::rlc::detail::typeCheckInteralOp(*this, builder, acceptable, mlir::rlc::BoolType::get(this->getContext()));
	}


	
	}];
}

class RLC_BoolExp<string mnemonic> : RLC_Dialect<mnemonic, [TypeCheckable, DeclareOpInterfaceMethods<Serializable>, DeclareOpInterfaceMethods<CompileTimeEvaluable>]> {

    let extraClassDeclaration = [{
	llvm::StringRef getInfixSyntax();

	
	mlir::LogicalResult typeCheck(
			mlir::rlc::ModuleBuilder& builder)
	{
		llvm::SmallVector<mlir::Type> acceptable;
		acceptable.push_back(mlir::rlc::BoolType::get(this->getContext()));
		return mlir::rlc::detail::typeCheckInteralOp(*this, builder, acceptable, mlir::rlc::BoolType::get(this->getContext()));
	}

	
	}];
}

def RLC_AddOp : RLC_InternalOp<"add", [DeclareOpInterfaceMethods<ConstraintsAnalyzable>]> {
  let summary = "add expression.";

  let description = [{
	add expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);
  let results = (outs AnyRLCScalarType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, lhs.getType(), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_MultOp : RLC_InternalOp<"mul"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);
  let results = (outs AnyRLCScalarType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, lhs.getType(), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_DivOp : RLC_InternalOp<"div"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);
  let results = (outs AnyRLCScalarType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, lhs.getType(), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_FromByteArrayOp : RLC_Dialect<"from_byte_array", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins RLCArrayOrUnkownType:$lhs, RLC_ShugarizedTypeAttr:$shugarized_type);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$lhs `:` type($lhs) `->` type($result) $shugarized_type attr-dict
  }];
}

def RLC_AsByteArrayOp : RLC_Dialect<"as_byte_array", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins  AnyRLCScalarType:$lhs);
  let results = (outs RLCArrayOrUnkownType:$result);

  let assemblyFormat = [{
	$lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_IsDoneOp : RLC_Dialect<"is_done"> {
  let arguments = (ins  AnyType:$coro_frame);
  let results = (outs RLC_BoolType:$result);

  let assemblyFormat = [{
	$coro_frame `:` type($coro_frame) `->` type($result) attr-dict
  }];

  let builders = [
        OpBuilder<(ins "mlir::Value":$coro_frame), [{
            build($_builder, $_state, mlir::rlc::BoolType::get($_builder.getContext()), coro_frame);
    }]>];
}

def RLC_CastOp : RLC_Dialect<"cast", [DeclareOpInterfaceMethods<TypeCheckable>,DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins  AnyRLCScalarType:$lhs);
  let results = (outs AnyRLCScalarType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Type":$target), [{
            build($_builder, $_state, target, lhs);
    }]>];

  let assemblyFormat = [{
	$lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_MinusOp : RLC_InternalOp<"minus" > {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs);
  let results = (outs AnyRLCScalarType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs), [{
            build($_builder, $_state, lhs.getType(), lhs);
    }]>];

  let assemblyFormat = [{
	$lhs `:` type($lhs) `->` type($result) attr-dict
  }];
  let hasFolder = 1;
}

def RLC_ReminderOp : RLC_InternalOp<"reminder"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);
  let results = (outs AnyRLCScalarType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, lhs.getType(), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}


def RLC_InitOp : RLC_Dialect<"init", [DeclareOpInterfaceMethods<TypeCheckable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs);

  let assemblyFormat = [{
	$lhs `:` type($lhs) attr-dict
  }];

    let extraClassDeclaration = [{
	
	llvm::StringRef getInfixSyntax();
	
	}];

}

def RLC_ImplicitAssignOp : RLC_Dialect<"implicit_assign", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$lhs, AnyType:$rhs);

  let assemblyFormat = [{
	 $lhs `:` type($lhs) `,` $rhs `:` type($rhs)  attr-dict
  }];
}

def RLC_BuiltinAsPtr : RLC_Dialect<"builtin_as_ptr", [DeclareOpInterfaceMethods<TypeCheckable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$value);

  let results = (outs RLC_IntegerType:$result);

  let assemblyFormat = [{
	 $value`:` type($value) `->` type($result) attr-dict
  }];

  let builders = [
        OpBuilder<(ins "mlir::Value":$value), [{
            build($_builder, $_state, mlir::rlc::IntegerType::getInt64($_builder.getContext()), value);
    }]>];
}

def RLC_BuiltinMangledNameOp : RLC_Dialect<"builtin_mangled_name", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$value);

  let results = (outs RLC_StringLiteralType:$result);

  let assemblyFormat = [{
	 $value`:` type($value) `->` type($result) attr-dict
  }];

  let builders = [
        OpBuilder<(ins "mlir::Value":$value), [{
            build($_builder, $_state, mlir::rlc::StringLiteralType::get($_builder.getContext()), value);
    }]>];
}

def RLC_BuiltinAssignOp : RLC_Dialect<"builtin_assign", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<ConstraintsAnalyzable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);

  let assemblyFormat = [{
	 $lhs `:` type($lhs) `,` $rhs `:` type($rhs)  attr-dict
  }];
}

def RLC_AssignOp : RLC_Dialect<"assign", [DeclareOpInterfaceMethods<TypeCheckable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$lhs, AnyType:$rhs);

  let assemblyFormat = [{
	 $lhs `:` type($lhs) `,` $rhs `:` type($rhs) attr-dict
  }];
}

def RLC_NotOp : RLC_BoolExp<"not"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins RLCBoolOrUnkownType:$lhs);
  let results = (outs RLCBoolOrUnkownType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs), [{
            build($_builder, $_state, lhs.getType(), lhs);
    }]>];

  let assemblyFormat = [{
	$lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}


def RLC_SubOp : RLC_InternalOp<"sub", [DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);
  let results = (outs AnyRLCScalarType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, lhs.getType(), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$lhs `:` type($lhs) `,` $rhs `:` type($rhs) `->` type($result) attr-dict
  }];
}

def RLC_OrOp : RLC_BoolExp<"or"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins RLCBoolOrUnkownType:$lhs, RLCBoolOrUnkownType:$rhs);
  let results = (outs RLCBoolOrUnkownType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, BoolType::get(lhs.getContext()), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_AndOp : RLC_BoolExp<"and"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins RLCBoolOrUnkownType:$lhs, RLCBoolOrUnkownType:$rhs);
  let results = (outs RLCBoolOrUnkownType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, BoolType::get(lhs.getContext()), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_GreaterOp : RLC_RelationalOp<"greater"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);
  let results = (outs RLCBoolOrUnkownType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, BoolType::get(lhs.getContext()), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_LessOp : RLC_RelationalOp<"less"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);
  let results = (outs RLCBoolOrUnkownType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, BoolType::get(lhs.getContext()), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_GreaterEqualOp : RLC_RelationalOp<"greater_equal"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);
  let results = (outs RLCBoolOrUnkownType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, BoolType::get(lhs.getContext()), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_LessEqualOp : RLC_RelationalOp<"less_equal"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyRLCScalarType:$lhs, AnyRLCScalarType:$rhs);
  let results = (outs RLCBoolOrUnkownType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, BoolType::get(lhs.getContext()), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_EqualOp : RLC_RelationalOp<"equal"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$lhs, AnyType:$rhs);
  let results = (outs RLCBoolOrUnkownType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, BoolType::get(lhs.getContext()), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}

def RLC_NotEqualOp : RLC_RelationalOp<"not_equal"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$lhs, AnyType:$rhs);
  let results = (outs RLCBoolOrUnkownType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Value":$lhs, "mlir::Value":$rhs), [{
            build($_builder, $_state, BoolType::get(lhs.getContext()), lhs, rhs);
    }]>];

  let assemblyFormat = [{
	$rhs `:` type($rhs) `,` $lhs `:` type($lhs) `->` type($result) attr-dict
  }];
}


def RLC_ConditionOp : RLC_Dialect<"condition", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "a condition in the braces of an action or function";

  let description = [{
    Holds when its operand does. When the operand is a Bool, type checking replaces the operation with it. In an action statement any other operand is a validator, and the operation becomes a call to is_valid. Elsewhere it is an error.
  }];

  let arguments = (ins AnyType:$validator);
  let results = (outs RLC_BoolType:$result);

  let assemblyFormat = [{
	$validator `:` type($validator) `->` type($result) attr-dict
  }];

  let builders = [
        OpBuilder<(ins "mlir::Value":$validator), [{
            build($_builder, $_state, mlir::rlc::BoolType::get($_builder.getContext()), validator);
    }]>];
}

def RLC_CurrentFrameOp : RLC_Dialect<"current_frame"> {
  let summary = "the frame of the action whose precondition is being checked";

  let description = [{
    Until actions are lowered, no value stands for the frame of an action inside of its own preconditions. Lowering replaces this operation with the frame passed to the precondition.
  }];

  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	`->` type($result) attr-dict
  }];
}

def RLC_CurrentActionResumeIndex : RLC_Dialect<"current_action_resume_index"> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins I64Attr:$index);


  let assemblyFormat = [{
	$index attr-dict
  }];
}

def RLC_Branch : RLC_Dialect<"br", [Terminator, DeclareOpInterfaceMethods<BranchOpInterface>] > {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let successors = (successor AnySuccessor:$destination);


  let assemblyFormat = [{
	$destination attr-dict
  }];
}

def RLC_CondBranch : RLC_Dialect<"crb", [Terminator, DeclareOpInterfaceMethods<BranchOpInterface>, DeclareOpInterfaceMethods<ConstraintsAnalyzable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins RLCBoolOrUnkownType:$cond);

  let successors = (successor AnySuccessor:$true_branch, AnySuccessor:$false_branch);


  let assemblyFormat = [{
	$cond type($cond) $true_branch $false_branch attr-dict
  }];
}

def RLC_ActionsStatement : RLC_Dialect<"actions_statement", [NoRegionArguments, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>, DeclareOpInterfaceMethods<RegionBranchOpInterface, ["getRegionInvocationBounds", "getSuccessorInputs"]>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let regions = (region
  VariadicRegion<AnyRegion>:$actions
  );


  let assemblyFormat = [{
	$actions attr-dict
  }];
}

def RLC_FlatActionStatement : RLC_Dialect<"flat_actions_statement", [Terminator, DeclareOpInterfaceMethods<BranchOpInterface>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let successors = (successor VariadicSuccessor<AnySuccessor>:$nexts);


  let assemblyFormat = [{
	$nexts attr-dict
  }];
}

def RLC_SelectBranch : RLC_Dialect<"switch", [Terminator, DeclareOpInterfaceMethods<BranchOpInterface>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins RLC_IntegerType:$cond, I64ArrayAttr:$indexes);

  let successors = (successor VariadicSuccessor<AnySuccessor>:$nexts);


  let assemblyFormat = [{
	$cond type($cond) $indexes $nexts attr-dict
  }];

  let extraClassDeclaration = [{
      Block* getSuccessorFromIndex(int64_t i);
  }];
}

def RLC_StorageCast : RLC_Dialect<"storage_cast", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "Turns context and frame types into a regular type";

  let description = [{
    A storage cast is a cast introduced in actions to erase the type informations that refers to the location where a variable will be allocated. For example, if the argument of a action is `ctx Int a`, then before each use of `a` a storage cast must be introduced to remove the ctx qualifier. This operation should not appear in a regular function.
  }];

  let arguments = (ins AnyType:$operand);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$operand `:` type($operand) `->` type($result) attr-dict
  }];
}

def RLC_UnresolvedReference : RLC_Dialect<"unresolved_ref", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<TypeUser>]> {
  let summary = "statement list.";

  let arguments = (ins StrAttr:$name, OptionalAttr<ArrayAttr>:$written_template_arguments);
  let description = [{
	expression. The callee of f<Int>(x) has the ShugarizedTypeAttr of Int in
	written_template_arguments.
  }];
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$name `:` type($result) attr-dict
  }];

  let builders = [
        OpBuilder<(ins "llvm::StringRef":$name), [{
            build($_builder, $_state, UnknownType::get($_builder.getContext()), name);
    }]>,
        OpBuilder<(ins "mlir::Type":$type, "llvm::StringRef":$name), [{
            build($_builder, $_state, type, name, mlir::ArrayAttr());
    }]>];
}

def RLC_UnresolvedMemberAccess : RLC_Dialect<"unresolved_access", [DeclareOpInterfaceMethods<TypeCheckable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins AnyType:$value, StrAttr:$member_name);
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$value `:` type($value)  $member_name `:` type($result) attr-dict 
  }];
}

def RLC_ClassFieldDeclaration : RLC_Dialect<"class_field", [DeclareOpInterfaceMethods<TypeUser>, DeclareOpInterfaceMethods<Serializable>]> { 
  let arguments = (ins RLC_ClassFieldDeclarationAttr:$declaration);

  let assemblyFormat = [{
	$declaration attr-dict
  }];
}

def RLC_ClassDeclaration : RLC_Dialect<"class_decl", [NoTerminator, NoRegionArguments, HasOnlyGraphRegion, DeclareOpInterfaceMethods<TypeDeclarer>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary = "constant.";

  let description = [{
	expression.
  }];

  let arguments = (ins StrAttr:$name,  DefaultValuedAttr<TypeArrayAttr, "{}">:$template_parameters, OptionalAttr<RLC_SourceRangeAttr>:$type_location);
  let results = (outs AnyType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Type":$class_type, "llvm::StringRef":$name, "mlir::ArrayRef<mlir::Type>":$template_parameters, "mlir::rlc::SourceRangeAttr":$type_location), [{
            build($_builder, $_state, class_type, $_builder.getStringAttr(name), $_builder.getTypeArrayAttr(template_parameters), type_location);
    }]>,
        OpBuilder<(ins "llvm::StringRef":$name, "mlir::ArrayRef<mlir::Type>":$template_parameters, "mlir::rlc::SourceRangeAttr":$type_location), [{
            build($_builder, $_state, mlir::rlc::ClassType::getIdentified($_builder.getContext(), name, template_parameters), $_builder.getStringAttr(name), $_builder.getTypeArrayAttr(template_parameters), type_location);
    }]>,
        OpBuilder<(ins "llvm::StringRef":$name, "mlir::ArrayRef<mlir::Type>":$template_parameters), [{
            build($_builder, $_state, mlir::rlc::ClassType::getIdentified($_builder.getContext(), name, template_parameters), $_builder.getStringAttr(name), $_builder.getTypeArrayAttr(template_parameters), nullptr);
    }]>,
];

  let regions = (region
  AnyRegion:$body
  );

  let extraClassDeclaration = [{
      mlir::rlc::ClassFieldDeclarationAttr getMemberField(size_t i);

      llvm::SmallVector <mlir::rlc::ClassFieldDeclarationAttr, 4> getMemberFields(); 

  }];

  let assemblyFormat = [{
	$name ( `template_parameters` $template_parameters^ )? type($result) $body (`location` `=` $type_location^ )? attr-dict 
  }];
}

def RLC_BuiltinRuntineTypeGlobal : RLC_Dialect<"builtin_runtime_type_global"> {

  let summary = "Rapresents a builtin type runtime information";

  let arguments = (ins StrAttr:$name);

  let results = (outs RLC_TypeType:$result);

  let assemblyFormat = [{
	$name type($result) attr-dict 
  }];

  let builders = [
        OpBuilder<(ins "llvm::StringRef":$name), [{
            build($_builder, $_state, TypeType::get($_builder.getContext()), name);
    }]>];
}

def RLC_ArrayRuntimeTypeGlobal : RLC_Dialect<"array_runtime_type_global"> {

  let summary = "Rapresents a array type runtime information";

  let arguments = (ins RLC_TypeType:$underlying, I64Attr:$size);

  let results = (outs RLC_TypeType:$result);

  let assemblyFormat = [{
	$underlying type($underlying) `,` $size type($result) attr-dict 
  }];

  let builders = [
        OpBuilder<(ins "mlir::Value":$underlying, "size_t":$size), [{
            build($_builder, $_state, TypeType::get($_builder.getContext()), underlying, size);
    }]>];
}


def RLC_FunctionRuntimeTypeGlobal : RLC_Dialect<"function_runtime_type_global"> {

  let summary = "Rapresents a function type runtime information";

  let arguments = (ins RLC_TypeType:$output, Variadic<RLC_TypeType>:$inputs);

  let results = (outs RLC_TypeType:$result);

  let assemblyFormat = [{
	`(` $inputs type($inputs) `->` $output type($output) `)` type($result) attr-dict 
  }];

  let builders = [
        OpBuilder<(ins "mlir::Value":$output, CArg<"mlir::ValueRange", "{}">:$inputs), [{
            build($_builder, $_state, TypeType::get($_builder.getContext()), output, inputs);
    }]>];
}

def RLC_ClassRuntimeTypeGlobal : RLC_Dialect<"class_runtime_type_global"> {

  let summary = "Rapresents a class type runtime information";

  let arguments = (ins StrAttr:$name, Variadic<RLC_TypeType>:$fields, StrArrayAttr:$field_names);

  let results = (outs RLC_TypeType:$result);

  let assemblyFormat = [{
	$name `(` $fields type($fields) `,` $field_names `)` type($result) attr-dict 
  }];

  let builders = [
        OpBuilder<(ins "llvm::StringRef":$name, CArg<"mlir::ValueRange", "{}">:$fields, CArg<"mlir::ArrayAttr", "{}">:$fieldNames), [{
            build($_builder, $_state, TypeType::get($_builder.getContext()), name, fields, fieldNames);
    }]>];
}


def RLC_MemMove : RLC_Dialect<"mem_move"> {

  let arguments = (ins AnyType:$dest, AnyType:$source);

  let assemblyFormat = [{
	$dest type($dest) `=` $source type($source) attr-dict 
  }];
}

def RLC_MemSetZero : RLC_Dialect<"mem_set_zero"> {

  let arguments = (ins AnyType:$dest);

  let assemblyFormat = [{
	$dest type($dest) attr-dict 
  }];
}

def RLC_TemplateInstantiationOp : RLC_Dialect<"template_instantiation", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {

  let description = [{
	The instance of inputTemplate that has the type of result. The type does not
	tell which instance it is when a template parameter cannot be deduced from
	the arguments of the function, as in fun<T> name() -> StringLiteral. In that
	case template_arguments has what each template parameter stands for, else it
	is empty.
  }];

  let arguments = (ins FunctionType:$inputTemplate, DefaultValuedAttr<TypeArrayAttr, "{}">:$template_arguments);

  let results = (outs FunctionType:$result);

  let builders = [
        OpBuilder<(ins "mlir::Type":$type, "mlir::Value":$inputTemplate, "mlir::TypeRange":$template_arguments), [{
            build($_builder, $_state, type, inputTemplate, $_builder.getTypeArrayAttr(llvm::to_vector(template_arguments)));
    }]>];

  let assemblyFormat = [{
	$inputTemplate type($inputTemplate) `->` type($result) attr-dict 
  }];
}

def RLC_NullOp : RLC_Dialect<"null"> {

  let results = (outs RLC_OwningPtrType:$result);

  let assemblyFormat = [{
	type($result) attr-dict 
  }];
}

def RLC_BracketsOp : RLC_Dialect<"brackes", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {

  let arguments = (ins AnyType:$input);

  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$input type($input) `->` type($result) attr-dict 
  }];
}

def RLC_ValueUpcastOp : RLC_Dialect<"value_upcast", [DeclareOpInterfaceMethods<CompileTimeEvaluable>, DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {

  let arguments = (ins AnyType:$input);

  let results = (outs AnyType:$result);

  let assemblyFormat = [{
	$input type($input) `->` type($result) attr-dict 
  }];
}

def RLC_FunctionMetadataOp : RLC_Dialect<"function_metadata"> {
  let arguments = (ins FunctionType:$source_function, FunctionType:$precondition_function);

  let assemblyFormat = [{
	$source_function type($source_function) $precondition_function type($precondition_function) attr-dict 
  }];
}

def RLC_UnderTypeCheckMarker : RLC_Dialect<"under_type_check", [DeclareOpInterfaceMethods<TypeCheckable>]> {
  let summary="used then them removed in type check to mark who si being currently typechecked";
  let assemblyFormat = "attr-dict";
}

def RLC_AbortOp : RLC_Dialect<"abort", [Terminator]> {
  let summary="terminates the execution.";

  let arguments = (ins StrAttr:$message);
  
  let assemblyFormat = "$message attr-dict";
}

def RLC_AssertOp : RLC_Dialect<"assert", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let summary="terminates the execution if the assertion does not evaluate to true.";

  let arguments = (ins RLCBoolOrUnkownType:$assertion, StrAttr:$message);

  let assemblyFormat = "$assertion type($assertion) attr-dict";
}

def RLC_UncheckedCanOp : RLC_Dialect <"unchecked_can", [DeclareOpInterfaceMethods<TypeCheckable>, NoTerminator, NoRegionArguments]> {
  let results = (outs AnyType:$result);

  let assemblyFormat = [{
        $body attr-dict `:` type($result)
    }];

  let regions = (region
    AnyRegion:$body
  );

  let builders = [
        OpBuilder<(ins), [{
			auto resultType = mlir::rlc::UnknownType::get(
					$_builder.getContext());
			build($_builder, $_state, resultType);
  }]>];
}

def RLC_CanOp : RLC_Dialect <"can", [DeclareOpInterfaceMethods<TypeCheckable>, DeclareOpInterfaceMethods<Serializable>]> {
  let arguments = (ins AnyFunctionType:$callee);

  let results = (outs FunctionType:$result);

  let assemblyFormat = [{
        $callee `:` type($callee) attr-dict `:` type($result)
    }];

  let builders = [
        OpBuilder<(ins "mlir::Value":$value), [{
			auto resultType = mlir::FunctionType::get(
					value.getContext(),
					mlir::cast<FunctionType>(value.getType()).getInputs(),
					mlir::rlc::BoolType::get(value.getContext()));
			build($_builder, $_state, resultType, value);
  }]>];
}
