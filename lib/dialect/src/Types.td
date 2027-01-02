// Include the definition of the necessary tablegen constructs for defining
// our types.
include "mlir/IR/AttrTypeBase.td"
include "Dialect.td"
include "mlir/IR/OpBase.td"
include "Interfaces.td"



// It's common to define a base classes for types in the same dialect. This
// removes the need to pass in the dialect for each type, and can also be used
// to define a few fields ahead of time.
class RLC_Type<string name, string typeMnemonic, list<Trait> traits = []>
    : TypeDef<RLC_Dialect, name, traits> {
  let mnemonic = typeMnemonic;
}

// Here is a simple definition of an "integer" type, with a width parameter.
def RLC_IntegerType : RLC_Type<"Integer", "int", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC builtin integer type";
  let description = [{
    Implementation agnostic integer type.
  }];

  let parameters = (ins "int64_t":$size);

  /// Here we define the textual format of the type declaratively, which will
  /// automatically generate parser and printer logic. This will allow for
  /// instances of the type to be output as, for example:
  ///
  ///    !my.int<10> // a 10-bit integer.
  ///

  /// Indicate that our type will add additional verification to the parameters.
  let genVerifyDecl = 0;

  let extraClassDeclaration = [{
	  static mlir::rlc::IntegerType getInt64(mlir::MLIRContext* ctx) {
		return mlir::rlc::IntegerType::get(ctx, 64);
	  }
	  static mlir::rlc::IntegerType getInt8(mlir::MLIRContext* ctx) {
		return mlir::rlc::IntegerType::get(ctx, 8);
	  }

  }];

  let assemblyFormat = "`<` $size`>`";
}

def RLC_StringLiteralType : RLC_Type<"StringLiteral", "str_literal", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC string literal type";
  let description = [{
    Implementation agnostic float type.
  }];
}

def RLC_VoidType : RLC_Type<"Void", "void"> {
  let summary = "RLC builtin void type";
  let description = [{
    Result type of functions that return no value.
  }];

}

def RLC_FloatType : RLC_Type<"Float", "float", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC builtin float type";
  let description = [{
    Implementation agnostic float type.
  }];

}

def RLC_BoolType : RLC_Type<"Bool", "bool", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC builtin bool type";
  let description = [{
    Implementation agnostic bool type.
  }];
}

def RLC_ReferenceType : RLC_Type<"Reference", "ref", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC reference type";
  let description = [{
    reference type.
  }];

  let parameters = (ins "Type":$underlying);
  let assemblyFormat = "`<` $underlying `>`";
  let builders = [
	  TypeBuilderWithInferredContext<(ins "mlir::Type":$underlying),[{
		return 	mlir::rlc::ReferenceType::get(underlying.getContext(), underlying);
	  }]>,
  ];
}

def RLC_OwningPtrType : RLC_Type<"OwningPtr", "owning_ptr", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC owning pointer type";
  let description = [{
    Pointer to a value of the underlying type allocated on the heap.
  }];

  let parameters = (ins "Type":$underlying);
  let assemblyFormat = "`<` $underlying `>` ";

  let builders = [
	  TypeBuilderWithInferredContext<(ins "mlir::Type":$underlying),[{
		return 	mlir::rlc::OwningPtrType::get(underlying.getContext(), underlying);
	  }]>,
  ];
}

def RLC_AlternativeType : RLC_Type<"Alternative", "alternative", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC alternative type";
  let description = [{
    Alternative type.
  }];

  let parameters = (ins ArrayRefParameter<"Type">:$underlying, StringRefParameter<>:$name);
  let assemblyFormat = "`<`$name $underlying `>` ";
  let extraClassDeclaration = [{
	  std::string getMangledName();
  }];

}


def RLC_ArrayType : RLC_Type<"Array", "array", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC array type";
  let description = [{
    Class type.
  }];

  let extraClassDeclaration = [{
	  int64_t getArraySize();
  }];

  let parameters = (ins "Type":$underlying, "mlir::Type":$size);
  let assemblyFormat = "`<` $underlying `:` $size`>` ";
  let builders = [
	  TypeBuilder<(ins "mlir::Type":$underlying ,"int64_t":$size),[{
		return 	ArrayType::get($_ctxt, underlying, mlir::rlc::IntegerLiteralType::get($_ctxt, size));
	  }]>,
  ];
}

def RLC_TypeUse : RLC_Type<"ScalarUse", "type_use"> {
  let summary = "RLC type written by the user before type checking";
  let description = [{
    type that rappresents a not yet type checked type use.
  }];
	let parameters = (ins OptionalParameter<"Type">:$underlying, StringRefParameter<>:$read_type, "mlir::Type":$size, OptionalArrayRefParameter<"Type">:$explicit_template_parameters);
  let assemblyFormat = "`<`  $read_type (`[` $explicit_template_parameters^ `]`)? `array_size` `=` $size (`:` $underlying^ )?`>`";

  let builders = [
	  TypeBuilder<(ins "mlir::Type":$underlying),[{
		return 	ScalarUseType::get($_ctxt, underlying, "", mlir::rlc::IntegerLiteralType::get($_ctxt, 0), {});
	  }]>,
	  TypeBuilder<(ins "llvm::StringRef":$name, CArg<"int64_t", "0">:$size, CArg<"mlir::TypeRange", "{}">:$template_parameters),[{
		return ScalarUseType::get($_ctxt, name, mlir::rlc::IntegerLiteralType::get($_ctxt, size), template_parameters);
	  }]>,
	  TypeBuilder<(ins "llvm::StringRef":$name, "mlir::Type":$size, CArg<"mlir::TypeRange", "{}">:$template_parameters),[{
assert(size != nullptr);
		llvm::SmallVector<mlir::Type, 3> templates(template_parameters.begin(), template_parameters.end());
		return ScalarUseType::get($_ctxt, nullptr, name, size, templates);
	  }]>,
  ];
}

def RLC_Unknown : RLC_Type<"Unknown", "unknown"> {
  let summary = "RLC placeholder for a type not deduced yet";
  let description = [{
    Type of values whose type is deduced by the type checker, such as
    globals initialized by a call before the type of the function is known.
  }];
}


def RLC_FunctionTypeUse : RLC_Type<"FunctionUse", "function"> {
  let summary = "RLC function type written by the user before type checking";
  let description = [{
    The last sub type is the result, the others are the arguments.
  }];
	let parameters = (ins ArrayRefParameter<"Type">:$subTypes);
  let assemblyFormat = "`(` $subTypes `)`";
}


def RLC_TypeType : RLC_Type<"Type", "type", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC type of type";
  let description = [{
	rapresents the informations kmown at run time of a compile time type.
  }];
}

// A pack is a single substitution until its enclosing class is rebuilt.
def RLC_TypePackType : RLC_Type<"TypePack", "type_pack"> {
  let parameters = (ins OptionalArrayRefParameter<"Type">:$elements);
  let assemblyFormat = "`<` (`[` $elements^ `]`)? `>`";
}

def RLC_PackExpansionType : RLC_Type<"PackExpansion", "pack_expansion", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let parameters = (ins "Type":$pattern);
  let assemblyFormat = "`<` $pattern `>`";
}

def RLC_TypePatternType : RLC_Type<"TypePattern", "type_pattern"> {
  let parameters = (ins "Type":$pattern);
  let assemblyFormat = "`<` $pattern `>`";
}

def RLC_UncheckedTemplateParameterType : RLC_Type<"UncheckedTemplateParameter", "unchecked_template_parameter"> {
  let summary = "RLC type rappresenting a template paremeter before typechecking";
  let description = [{
	 rapresents template parameter before typecheckng
  }];
  // value_type is the type written before the name when it is more than a
  // name, as in Face[3] Faces. Of a trait with parameters, as in Deck<Int> T,
  // it is the whole trait.
  let parameters = (ins StringRefParameter<>:$name, OptionalParameter<"mlir::StringAttr", "\"\"">:$trait, "bool":$is_pack, OptionalParameter<"mlir::Type">:$value_type);
  let assemblyFormat = "`<`  $name (`:` $trait^ )? struct($is_pack, $value_type) `>`";
  let builders = [TypeBuilder<(ins "llvm::StringRef":$name, "mlir::StringAttr":$trait), [{
    return $_get($_ctxt, name, trait, false, mlir::Type());
  }]>, TypeBuilder<(ins "llvm::StringRef":$name, "mlir::StringAttr":$trait, "bool":$is_pack), [{
    return $_get($_ctxt, name, trait, is_pack, mlir::Type());
  }]>];
}


def RLC_TemplateParameterType : RLC_Type<"TemplateParameter", "template_parameter", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC type rappresenting a template paremeter";
  let description = [{
	 rapresents template parameter
  }];
  // a parameter receives a type, or, when value_type is set, a value of that
  // type, as the Int N of an array size
  let parameters = (ins StringRefParameter<>:$name, OptionalParameter<"mlir::rlc::TraitMetaType">:$trait, OptionalParameter<"mlir::Type">:$value_type, "bool":$is_pack);
  let assemblyFormat = "`<`  $name (`:` $trait^ )? struct($value_type, $is_pack) `>`";
  let builders = [TypeBuilder<(ins "llvm::StringRef":$name, "mlir::rlc::TraitMetaType":$trait, "mlir::Type":$value_type), [{
    return $_get($_ctxt, name, trait, value_type, false);
  }]>];
  let extraClassDeclaration = [{
    // receives a value instead of a type
    bool isValueParameter() const { return getValueType() != nullptr; }
    // receives an Int, as array sizes do
    bool isIntParameter() const;
  }];
}

def RLC_TraitMetaType : RLC_Type<"TraitMeta", "trait", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC type rappresenting a trait type";
  let description = [{
	 rapresents a trait meta type
  }];
  let parameters = (ins StringRefParameter<>:$name, ArrayRefParameter<"mlir::Type">:$template_parameters, ArrayRefParameter<"FunctionType">:$requested_function_types, ArrayRefParameter<"mlir::StringAttr">:$requested_function_names, ArrayRefParameter<"mlir::ArrayAttr">:$requested_function_arg_names);

  let assemblyFormat = "`<`  $name  `[` $template_parameters `]` `[`$requested_function_types `]` `[` $requested_function_names `]` `[`$requested_function_arg_names `]` `>`";

  let extraClassDeclaration = [{

	mlir::LogicalResult typeRespectsTrait(mlir::Location callPoint, mlir::Type type, mlir::rlc::SymbolTable<mlir::Value> &table);
	private:
	mlir::LogicalResult typeRespectsTraitFunctionDeclaration(mlir::Location callPoint, mlir::Type type, mlir::rlc::SymbolTable<mlir::Value> &table, size_t FuctionDeclarationIndex);
	public:
  }];
}

def RLC_ContextType : RLC_Type<"Context", "ctx", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "Marks a type as being allocated externally to the action and needs to passed to every action.";
  let description = [{
        Marks a type as being allocated in the frame of a action and needs to be passed to every action.
  }];

  let parameters = (ins "Type":$underlying);
  let assemblyFormat = "`<` $underlying`>`";
  let builders = [
	  TypeBuilderWithInferredContext<(ins "mlir::Type":$underlying),[{
		return mlir::rlc::ContextType::get(underlying.getContext(), underlying);
	  }]>,
  ];
}

def RLC_AliasType : RLC_Type<"Alias", "alias", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>, DeclareTypeInterfaceMethods<RLC_Renemable>]> {
  let summary = "a type created by the using X = Y statements";
  let description = [{
Syntactical shugar type that is kept around to allow for LSP renames, better errors and so on. It does nothing for semantics of the program and never appears on values.
  }];

  let parameters = (ins  StringRefParameter<>:$name, "Type":$underlying, OptionalArrayRefParameter<"Type">:$explicit_template_parameters);
  let assemblyFormat = "`<`$name `=` $underlying`>`";
  let builders = [
	  TypeBuilderWithInferredContext<(ins  "llvm::StringRef":$name, "mlir::Type":$underlying, CArg<"llvm::ArrayRef<mlir::Type>", "{}">:$explicit_template_parameters),[{
		return mlir::rlc::AliasType::get(underlying.getContext(), name, underlying, explicit_template_parameters);
	  }]>,
  ];
}

def RLC_TypeCallType : RLC_Type<"TypeCall", "type_call", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "a call to a compile time function written in a type position";
  let description = [{
	Created by the parser when a type is written as name(arguments). Before
	the call is evaluated, result is null. Once evaluated, the type converter
	that removes syntactic shugar returns the result, while the shugarized one
	keeps this type around so that the formatter and the LSP can see the call.
	A call whose arguments depend on parameters of an enclosing compile time
	function stays unevaluated until that function is evaluated.
  }];

  let parameters = (ins StringRefParameter<>:$name, OptionalArrayRefParameter<"Type">:$arguments, OptionalParameter<"Type">:$result);
  let assemblyFormat = "`<` $name (`(` $arguments^ `)`)? (`->` $result^)? `>`";
  let builders = [
	  TypeBuilder<(ins "llvm::StringRef":$name, "llvm::ArrayRef<mlir::Type>":$arguments), [{
		return mlir::rlc::TypeCallType::get($_ctxt, name, arguments, nullptr);
	  }]>,
  ];
}

def RLC_FrameType : RLC_Type<"Frame", "frame", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "Marks a type as being allocated in the frame of a action.";
  let description = [{
        Marks a type as being allocated in the frame of a action.
  }];

  let parameters = (ins "Type":$underlying);
  let assemblyFormat = "`<` $underlying`>`";
  let builders = [
	  TypeBuilderWithInferredContext<(ins "mlir::Type":$underlying),[{
		return mlir::rlc::FrameType::get(underlying.getContext(), underlying);
	  }]>,
  ];
}

// this types is here to abuse the type converter when lowering llvm ir
def RLC_ProxyType : RLC_Type<"Proxy", "proxy"> {
  let summary = "RLC type used to request the layout of a value when lowering";
  let description = [{
    While lowering to LLVM every RLC value is converted to a pointer. A proxy
    of a type converts to the LLVM type of the value itself.
  }];

  let parameters = (ins "Type":$underlying);
  let assemblyFormat = "`<` $underlying`>`";
  let builders = [
	  TypeBuilderWithInferredContext<(ins "mlir::Type":$underlying),[{
		return mlir::rlc::ProxyType::get(underlying.getContext(), underlying);
	  }]>,
  ];
}


def RLC_ConstantValueParameter : TypeParameter<"::mlir::rlc::ConstantValue", "a constant value"> {
  let printer = "$_printer << $_self.attribute";
  let parser = [{ [&]() -> ::mlir::FailureOr<::mlir::rlc::ConstantValue> {
    ::mlir::Attribute attribute;
    if ($_parser.parseAttribute(attribute))
      return ::mlir::failure();
    return ::mlir::rlc::ConstantValue{ attribute };
  }() }];
}

def RLC_ValueLiteralType : RLC_Type<"ValueLiteral", "value_literal", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "a constant value used as a template argument";
  let description = [{
    Integers are IntegerLiteralType. Floats, booleans and strings are builtin
    attributes, instances of classes and arrays are array attributes with one
    element for each field or element, members of enums are EnumValueAttr and
    alternatives are an array attribute holding the index of the active type
    and its value. Types are uniqued, so two arguments are the same type
    exactly when they hold the same value.
  }];
  let parameters = (ins "mlir::Type":$value_type, RLC_ConstantValueParameter:$constant);
  let assemblyFormat = "`<` $value_type `,` $constant `>`";
  let builders = [TypeBuilder<(ins "mlir::Type":$value_type, "mlir::Attribute":$value), [{
    return $_get($_ctxt, value_type, ::mlir::rlc::ConstantValue{ value });
  }]>];
  let extraClassDeclaration = [{
    mlir::Attribute getValue() const { return getConstant().attribute; }
  }];
}

def RLC_UncheckedValueLiteralType : RLC_Type<"UncheckedValueLiteral", "unchecked_value_literal", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "a literal written as a template argument";
  let description = [{
    Keeps the literal as written until the template it is passed to says
    which type it has. It is then replaced by a ValueLiteralType, or by an
    IntegerLiteralType for integers.
  }];
  let parameters = (ins "mlir::Attribute":$literal);
  let assemblyFormat = "`<` $literal `>`";
}

def RLC_IntegerLiteralType : RLC_Type<"IntegerLiteral", "int_literal", [DeclareTypeInterfaceMethods<RLC_RLCSerializable>]> {
  let summary = "RLC integer known at compile time";
  let description = [{
    Used as the size of arrays and as the value of Int template parameters.
  }];

  let parameters = (ins "int64_t":$value);
  let assemblyFormat = "`<` $value`>`";
}
