#ifndef _SYMB_VALUES__
#define _SYMB_VALUES__

#include "minimc/host/types.hpp"
#include "minimc/model/types.hpp"
#include "minimc/hash/hashing.hpp"
#include "minimc/model/variables.hpp"
#include "minimc/vm/value.hpp"
#include "minimc/vm/vmt.hpp"
#include "minimc/smt/smt.hpp"
#include "minimc/model/checkers/typechecker.hpp"
#include "smt/exceptions.hpp"
#include "minimc/support/feedback.hpp"
#include <limits>

namespace MiniMC {
  namespace Values {
    namespace Symb {
      template<MiniMC::Model::TypeID TID> 
      class TValue : public MiniMC::Hash::RandomHash  {
      public:
	TValue () : value(nullptr) {}
	TValue (MiniMC::Model::Value_ptr&& v) : value(std::move(v)) {}
	auto& getExpr () const {assert(value); return value;}
	std::ostream& output(std::ostream& os) const {
	  return value->output (os);
	}
	
	MiniMC::VMT::TriBool boolState () const {return MiniMC::VMT::TriBool::Unk;}

	auto getValue() const {return value;}
	static constexpr MiniMC::Model::TypeID tid ()  {return TID;}
      private:
	MiniMC::Model::Value_ptr value;
      };

      struct AllocBlock {
	AllocBlock (MiniMC::Model::Value_ptr ptr,MiniMC::Model::Value_ptr size) : pointer(ptr),size(size) {}
	MiniMC::Model::Value_ptr pointer;
	MiniMC::Model::Value_ptr size;
	
      };
      
      class MemoryValue : public MiniMC::Hash::RandomHash  {
      public:
	MemoryValue () : value(nullptr) {}
	MemoryValue (MiniMC::Model::Value_ptr&& v) : value(std::move(v)) {}
	auto& getExpr () const {assert(value); return value;}
	std::ostream& output(std::ostream& os) const {
	  return value->output (os);
	}

	void addAllocation (MiniMC::Model::Value_ptr pointer, MiniMC::Model::Value_ptr size) {
	  block.emplace_back(pointer,size);
	}
	auto& getBlock () const {return block;}
	auto getMemoryValue() const {return value;}
	void setMemoryValue(MiniMC::Model::Value_ptr&& v) { value = std::move(v); }
	MiniMC::Model::memory_space_t getMemorySpaceId() const { return memory_space_id; }
	void setMemorySpaceId(MiniMC::Model::memory_space_t id) { memory_space_id = id; }
	static constexpr MiniMC::Model::TypeID tid ()  {return MiniMC::Model::TypeID::Memory;}
      private:
	MiniMC::Model::Value_ptr value;
	std::vector<AllocBlock> block;
	MiniMC::Model::memory_space_t memory_space_id{0};
      };

      template<MiniMC::Model::TypeID id>
      inline std::ostream& operator<<(std::ostream& os, const TValue<id>& val) { return val.output(os); }

      inline std::ostream& operator<<(std::ostream& os, const MemoryValue& val) { return val.output(os); }
 
      
      using Value = MiniMC::VMT::GenericVal<TValue<MiniMC::Model::TypeID::I8>,
					    TValue<MiniMC::Model::TypeID::I16>,
					    TValue<MiniMC::Model::TypeID::I32>,
					    TValue<MiniMC::Model::TypeID::I64>,
					    TValue<MiniMC::Model::TypeID::Pointer>,
					    TValue<MiniMC::Model::TypeID::Pointer32>,
					    TValue<MiniMC::Model::TypeID::Bool>,
					    TValue<MiniMC::Model::TypeID::Aggregate>,
					    MemoryValue
					    >;
      
	template<MiniMC::Model::TypeID To>
	struct IntegerTypeConverter {
	  static MiniMC::Model::Type_ptr get()  {return MiniMC::Model::VoidType::get();}
	  static MiniMC::Model::Value_ptr makeIntegerValue(std::int64_t) ;
	  
	};
      
      template<>
      MiniMC::Model::Type_ptr IntegerTypeConverter<MiniMC::Model::TypeID::I8>::get()  {return MiniMC::Model::I8Type::get();}

      template<>
      MiniMC::Model::Value_ptr IntegerTypeConverter<MiniMC::Model::TypeID::I8>::makeIntegerValue(std::int64_t v)  {return MiniMC::Model::I8Integer::make(v);}
      
      
      
      template<>
      MiniMC::Model::Type_ptr IntegerTypeConverter<MiniMC::Model::TypeID::I16>::get()  {return MiniMC::Model::I16Type::get();}

      template<>
      MiniMC::Model::Value_ptr IntegerTypeConverter<MiniMC::Model::TypeID::I16>::makeIntegerValue(std::int64_t v)  {return MiniMC::Model::I16Integer::make(v);}
      
      
      template<>
      MiniMC::Model::Type_ptr IntegerTypeConverter<MiniMC::Model::TypeID::I32>::get()  {return MiniMC::Model::I32Type::get();}

      template<>
      MiniMC::Model::Value_ptr IntegerTypeConverter<MiniMC::Model::TypeID::I32>::makeIntegerValue(std::int64_t v)  {return MiniMC::Model::I32Integer::make(v);}
      
      
      template<>
      MiniMC::Model::Type_ptr IntegerTypeConverter<MiniMC::Model::TypeID::I64>::get()  {return MiniMC::Model::I64Type::get();}

      template<>
      MiniMC::Model::Value_ptr IntegerTypeConverter<MiniMC::Model::TypeID::I64>::makeIntegerValue(std::int64_t v)  {return MiniMC::Model::I64Integer::make(v);}
      
      
      template<>
      MiniMC::Model::Type_ptr IntegerTypeConverter<MiniMC::Model::TypeID::Pointer>::get()  {return MiniMC::Model::PointerType::get();}

      template<>
      MiniMC::Model::Type_ptr IntegerTypeConverter<MiniMC::Model::TypeID::Pointer32>::get()  {return MiniMC::Model::Pointer32Type::get();}

      class TypecheckedExpressionBuilder : public MiniMC::Model::ExpressionBuilder{
      public:
	MiniMC::Model::Value_ptr get () {
	  auto res = ExpressionBuilder::get();
	  
	  auto type = typechecker.CheckType(*res);
	   
	  
	  
	  if (type) {
	    return res;
	  }
	  else {
	    throw MiniMC::Support::Exception ("Not type correct expression");
	  }
	}
      private:
	MiniMC::Model::Checkers::TypeChecker typechecker {MiniMC::Support::Messager{}};
};
      
      class Operations {
      public:
	template <typename T>
        T Not(const T& l) const requires MiniMC::VMT::Integer<Value,T> {
	  TypecheckedExpressionBuilder builder;
	  builder << l.getValue();
	  builder.Not();
	  return builder.get();
        }

	template<class T>
	Value::Pointer PtrAdd (const Value::Pointer& p, const T& l) const requires MiniMC::VMT::Integer<Value,T> {
	  TypecheckedExpressionBuilder builder;
	  builder << p.getValue()
		  << l.getValue();
	  builder.PtrAdd();
	  return builder.get();
        
	}

	template<class T>
	Value::Pointer PtrSub (const Value::Pointer& p, const T& l) const requires MiniMC::VMT::Integer<Value,T> {
	  TypecheckedExpressionBuilder builder;
	  builder << p.getValue()
		  << l.getValue();
	  builder.PtrSub();
	  return builder.get();
	}

	Value::Pointer32 PtrToPtr32 (const Value::Pointer& p) const  {
	    TypecheckedExpressionBuilder builder;
	    builder << p.getValue();
	    builder.PtrToPtr32 ();
	    return builder.get();
	}

	Value::Pointer Ptr32ToPtr (const Value::Pointer32& p) const {
	    TypecheckedExpressionBuilder builder;
	    builder << p.getValue();
	    builder.Ptr32ToPtr ();
	    return builder.get();
	}

	
#define OPS					\
	X(Add)					\
	X(Sub)					\
	X(Mul)					\
	X(UDiv)					\
	X(SDiv)					\
	X(LShl)					\
	X(LShr)					\
	X(AShr)					\
	X(And)					\
	X(Or)					\
	X(Xor)					\
	

#define X(NN)								\
	template<typename T>						\
	T NN(const T& l, const T& r) const requires MiniMC::VMT::Integer<Value,T> { \
	  TypecheckedExpressionBuilder builder;			\
	  builder << l.getValue() <<  r.getValue();			\
	  builder.NN();							\
	  return builder.get();						\
									\
	}								
	OPS
#undef X
#undef OPS	
	
#define OPS						\
	X(SGt)						\
	X(SGe)						\
	X(UGt)						\
	X(UGe)						\
	X(SLt)						\
	X(SLe)						\
	X(ULt)						\
	X(ULe)						\
	X(Eq)						\
	X(NEq)						\


#define X(NN)                                   \
	template <typename T>						\
	Value::Bool NN(const T& l, const T& r) const  requires MiniMC::VMT::Integer<Value, T>{ \
	  TypecheckedExpressionBuilder builder;			\
	  builder << l.getValue() << r.getValue();			\
	  builder.NN();							\
	  return Value::Bool{builder.get()};				\
	}
	
	OPS
	
#undef OPS
#undef X

	
	Value::Bool BoolNegate(const Value::Bool& l) const  { \
	  TypecheckedExpressionBuilder builder;			\
	  builder << l.getValue();					\
	  builder.LogNot();							\
	  return {builder.get()};				\
	}

	Value::Bool BoolAnd(const Value::Bool& l,const Value::Bool& r) const { \
	  TypecheckedExpressionBuilder builder;			\
	  builder << l.getValue() << r.getValue();			\
	  builder.LogAnd();							\
	  return {builder.get()};				\
	}

	template <class T>
	T ExtractBaseValue(const Value::Aggregate& value, const MiniMC::BV64 offset) const  {
	  TypecheckedExpressionBuilder builder;	\
	  builder << value.getValue() << MiniMC::Model::I64Integer::make(offset);
	  builder << IntegerTypeConverter<T::tid()>::get();
	  builder.ExtractValue();
	  return builder.get();
	  
	}
	
	Value::Aggregate ExtractAggregateValue(const Value::Aggregate& value, const MiniMC::BV64 offset, std::size_t size) const  {
	  TypecheckedExpressionBuilder builder;	\
	  builder << value.getValue() << MiniMC::Model::I64Integer::make(offset) << MiniMC::Model::AggregateType::get(size);
	  builder.ExtractValue();
	  return builder.get();
	  
	}

        template <class T>
        Value::Aggregate InsertBaseValue(const Value::Aggregate& aggrvalue, const MiniMC::BV64 offset, const T& insertee)  const requires (!MiniMC::VMT::MemoryC<Value,T>) {
	  TypecheckedExpressionBuilder builder;			\
	  builder << aggrvalue.getValue() << MiniMC::Model::I64Integer::make(offset) << insertee.getValue();
	  builder.InsertValue();
	  return builder.get ();
	}
	
	Value::Aggregate InsertAggregateValue(const Value::Aggregate& aggr, const MiniMC::BV64 offset, const Value::Aggregate& insertee) const {
	  TypecheckedExpressionBuilder builder;			\
	  builder << aggr.getValue() << MiniMC::Model::I64Integer::make(offset) << insertee.getValue();
	  builder.InsertValue();
	  return builder.get ();
	  
	}

	
#define OPS						\
	X(ZExt)						\
	X(SExt)						\
	X(Trunc)					\
	
#define X(NN)								\
	template<MiniMC::Model::TypeID To,class T>			\
	TValue<To> NN(const T& l) const  requires MiniMC::VMT::Integer<Value, T>{ \
	  TypecheckedExpressionBuilder builder;			\
	  builder << l.getValue() << IntegerTypeConverter<To>::get();	\
	  builder.NN ();						\
	  return TValue<To> {builder.get()};				\
	}
	
	OPS
#undef OPS
#undef X

#define OPS								\
	X(ZExt)								\
	X(SExt)								\
	
#define X(NN)								\
	template<MiniMC::Model::TypeID To>				\
	TValue<To> NN(const Value::Bool& l) const {				\
	  TypecheckedExpressionBuilder builder;			\
	  builder << l.getValue() << IntegerTypeConverter<To>::get();	\
	  builder.NN ();						\
	  return TValue<To> {builder.get()};				\
	}
	
	OPS
#undef X
#undef OPS

	template<typename T>
	Value::Bool IntToBool (const T& l) const requires MiniMC::VMT::Integer<Value,T> {
	  TypecheckedExpressionBuilder builder;    
	  builder << l.getValue();
	  builder << MiniMC::Model::BoolType::get();
	  builder.IntToBool ();
	  return {builder.get()};
	}

	template<class To,class From>
	To BitCast (const From& f) const requires MiniMC::VMT::Aggregate<Value,To>  {
	  TypecheckedExpressionBuilder builder;    
	  builder << f.getValue();
	  builder << MiniMC::Model::AggregateType::get(f.getValue()->getType()->getSize());
	  builder.BitCast ();
	  return builder.get();
	}

	template<class To,class From>
	To BitCast (const From& f) const requires (!MiniMC::VMT::Aggregate<Value,To>)  {
	  TypecheckedExpressionBuilder builder;    
	  builder << f.getValue();
	  builder << IntegerTypeConverter<To::tid()>::get();
	  builder.BitCast ();
	  return builder.get();
	}
	
	Value::I8 create (const MiniMC::Model::I8Integer& v) const {
	  return Value::I8 {MiniMC::Model::I8Integer::make (v.getValue())};
	}


	Value::Pointer create (const MiniMC::Model::Pointer& v) const {
	  return Value::Pointer {MiniMC::Model::Pointer::make (v.getValue())};
	}

	Value::Pointer32 create (const MiniMC::Model::Pointer32& v) const {
	  return Value::Pointer32 {MiniMC::Model::Pointer32::make (v.getValue())};
	}
	
	Value::I16 create (const MiniMC::Model::I16Integer& v) const {
	  return Value::I16 {MiniMC::Model::I16Integer::make (v.getValue())};
	  
	}

	Value::I32 create (const MiniMC::Model::I32Integer& v) const {
	  return Value::I32 {MiniMC::Model::I32Integer::make (v.getValue())};
	  
	}

	Value::I64 create (const MiniMC::Model::I64Integer& v) const {
	  return Value::I64 {MiniMC::Model::I64Integer::make (v.getValue())};
	  
	}

	Value::Bool create (const MiniMC::Model::Bool& v) const {
	  return Value::Bool {MiniMC::Model::Bool::make (v.getValue())};
	  
	}

	Value::Aggregate create (const MiniMC::Model::AggregateConstant& v) const {
	  auto data = v.getData();
	  return Value::Aggregate {MiniMC::Model::AggregateConstant::make (std::move(data))};
	  
	}

	
	Value::Memory create (const MiniMC::Model::MemoryConstant& v) const {
          Value::Memory mem{MiniMC::Model::MemoryConstant::make(const_cast<MiniMC::Model::MemoryConstant&>(v).getEntries())};
          for (auto e : v.getEntries()) {
            mem.addAllocation(MiniMC::Model::Pointer::make(e.getBasePtr()), MiniMC::Model::I64Integer::make  (e.getArr().getSize()));
	  }
          return mem;
	}
        

	Value defaultValue (const MiniMC::Model::Type& ty ) const {
	  switch (ty.getTypeID()) {
	  case MiniMC::Model::TypeID::I8:
	    return Value::I8{MiniMC::Model::Undef::make(MiniMC::Model::I8Type::get())};
	  case MiniMC::Model::TypeID::I16:
	    return Value::I16{MiniMC::Model::Undef::make(MiniMC::Model::I16Type::get())};
	  case MiniMC::Model::TypeID::I32:
	    return Value::I32{MiniMC::Model::Undef::make(MiniMC::Model::I32Type::get())};
	  case MiniMC::Model::TypeID::I64:
	    return Value::I64{MiniMC::Model::Undef::make(MiniMC::Model::I64Type::get())};
	  case MiniMC::Model::TypeID::Bool:
	    return Value::Bool{MiniMC::Model::Undef::make(MiniMC::Model::BoolType::get())};
	  case MiniMC::Model::TypeID::Aggregate:
	    return Value::Aggregate{MiniMC::Model::Undef::make(MiniMC::Model::AggregateType::get(ty.getSize()))};
	  case MiniMC::Model::TypeID::Memory:
	    return Value::Memory{MiniMC::Model::Undef::make(MiniMC::Model::MemoryType::get())};
	    
	  case MiniMC::Model::TypeID::Pointer:
	    return Value::Pointer{MiniMC::Model::Undef::make(MiniMC::Model::PointerType::get())};
	  case MiniMC::Model::TypeID::Pointer32:
	    return Value::Pointer32{MiniMC::Model::Undef::make(MiniMC::Model::Pointer32Type::get())};
	  
	  default:
	    throw MiniMC::Support::Exception ("should never get here");
	  }
	}
	
	std::generator<Value> create (const MiniMC::Model::Undef& undef ) const {
	  co_yield defaultValue (*undef.getType());
	}

	template<std::size_t bytes,class T>
	std::generator<Value::I8> extract (const T& t) const {
	  TypecheckedExpressionBuilder builder;
	  for (std::size_t i = 0; i < bytes; i++) {
	    builder << t.getValue();
	    if (i > 0) {
	      builder << IntegerTypeConverter<T::tid()>::makeIntegerValue(i*8);
	      builder.AShr ();
	    }
	    builder << IntegerTypeConverter<MiniMC::Model::TypeID::I8>::get ();
	    builder.Trunc();
	    auto val = builder.get();
	    co_yield Value::I8{std::move(val)};
	  }
	}
	
	std::generator<Value::I8> bytes (const Value::I8& v) const{
	  co_yield v;
	}
	std::generator<Value::I8> bytes (const Value::I16& v) const {
	  co_yield std::ranges::elements_of (extract<2> (v));
	}

	std::generator<Value::I8> bytes (const Value::I32& v)const{
	  co_yield std::ranges::elements_of (extract<4> (v));
	}

	std::generator<Value::I8> bytes (const Value::I64& v)const{
	  co_yield std::ranges::elements_of (extract<8> (v));
	}
	
	std::generator<Value::I8> bytes (const Value::Pointer&)const{throw MiniMC::Support::Exception {"not implemented"};}

	std::generator<Value::I8> bytes (const Value::Pointer32&)const{throw MiniMC::Support::Exception {"not implemented"};}

	std::generator<Value::I8> bytes (const Value::Aggregate&)const{throw MiniMC::Support::Exception {"not implemented"};}

	std::generator<Value::I8> extractbytes (const Value::Aggregate& l,std::size_t offset, std::size_t bytes)  const {
	  TypecheckedExpressionBuilder builder;
	  for (std::size_t i  = offset; i < bytes; ++i) {
	    builder << l.getValue();
	    builder << MiniMC::Model::I64Integer::make(i);
	    builder << MiniMC::Model::I8Type::get();
	    builder.ExtractValue();
	    co_yield Value::I8{builder.get()};
	  }
	}

		
      };

      class MemoryOps {
      public:
	std::generator<Value::I8> loadBytes(const Value::Memory& m, const typename Value::Pointer& p , std::size_t bytes) const {
	  TypecheckedExpressionBuilder builder;
	  for (std::size_t i  = 0; i < bytes; ++i) {
	    builder << m.getMemoryValue();
	    builder << p.getValue();
	    if (i) {
	      builder << MiniMC::Model::I64Integer::make(i);
	      builder.PtrAdd ();
	    }
	    builder << IntegerTypeConverter<MiniMC::Model::TypeID::I8>::get();
	    builder.Load();
	    auto val = builder.get();
	    co_yield Value::I8{std::move(val)};
	  }
	}

	
	Value::Memory store(const Value::Memory& m, const Value::Pointer& p, const Value::I8& val) const  {
	  TypecheckedExpressionBuilder builder;    
	  builder << m.getMemoryValue() << p.getValue() << val.getValue();
	  builder.Store();
	  Value::Memory copy{m};
	  copy.setMemoryValue(builder.get());
	  return copy;
	}
	
	
	// PArameter is size to allocate
	Value::Memory allocate(const Value::Memory& m, const Value::Pointer& p,const Value::I64& s) const {
	  Value::Memory copy{m};
	  copy.addAllocation (p.getValue(),s.getValue());
	  return copy;
	}

	Value::Bool valid_pointer(const Value::Memory& m, const Value::Pointer& p) const {
	  MiniMC::Model::ExpressionBuilder builder;
	  builder << std::make_shared<MiniMC::Model::Bool> (true);
	  for (auto& alloc : m.getBlock()) {
	    builder << p.getValue() << alloc.pointer;
	    builder.UGe();
	    builder << p.getValue() << alloc.pointer << alloc.size;
	    builder.PtrAdd().ULt();
	    builder.LogAnd().LogNot().LogAnd();
	  }
          builder.LogNot();
	  return Value::Bool{builder.get()};
	  
	}
	Value::Bool checkFree(const Value::Memory& m, const Value::Pointer& p, const Value::I64& s) const {
	  MiniMC::Model::ExpressionBuilder builder;
	  builder << p.getValue() << MiniMC::Model::Pointer::make(MiniMC::Model::pointer_t::makeNullPointer());
	  builder.NEq ();
	  for (auto& alloc : m.getBlock()) {
	    builder << p.getValue() << s.getValue();
	    builder.PtrAdd ();
	    builder << alloc.pointer;
	    builder.SGe();

	    builder << p.getValue();
	    builder << alloc.pointer << alloc.size;
	    builder.PtrAdd();
	    builder.SLe ();
	    

	    
	    builder.LogAnd ();
	    builder.LogNot ();

	    builder.LogAnd();
	  }
	  return Value::Bool{builder.get()};
	}
	
	Value::Pointer find_space(const Value::Memory& mem, const Value::I64&) const {
	  MiniMC::Model::ExpressionBuilder builder;
	  
	  builder.I64(0);
	  builder.I16(static_cast<MiniMC::BV16>(
            (static_cast<MiniMC::BV16>(mem.getMemorySpaceId()) << 8) |
            static_cast<MiniMC::BV16>(MiniMC::Model::PointerSegments::Heap)));
	  builder.pushI64Type();
	  builder.ZExt();
	  builder.I64 (64-16);
	  builder.LShl();
	  builder.Or();
	  builder << MiniMC::Model::Undef::make (MiniMC::Model::I16Type::get());
	  builder.pushI64Type();
	  builder.ZExt();
	  builder.I64 (32);
	  builder.LShl();
	  builder.Or();
	  
	  builder.pushPointerType ();
	  builder.BitCast();
	  
	  return Value::Pointer{builder.get()};
	  //return Value::Pointer{MiniMC::Model::Undef::make (MiniMC::Model::PointerType::get())};
	}
	
	Value::Memory free(const Value::Memory& m, const Value::Pointer&) const {
	  return  m;
	}  
      private:
      };

      class ConstraintSolver {
      public:
	ConstraintSolver (SMTLib::Context_ptr context= MiniMC::Support::SMT::SMTSolverRepository::get().getBackend("CVC4").value().makeContext()) : context(context),solver(context->getSolver()),translator(context) {
	}
	
	void push () {solver.push();}
	void pop () {solver.pop();}	
	void addConstraint (Value::Bool b) {
	  _cachedVer = MiniMC::VMT::Feasibility::Unknown;
	  MiniMC::Support::SubProgresSenderClearer clear {std::string {"Encoding"}};
	  auto form = translator.Translate(*b.getExpr());
	  solver.assert_formula(form);
	  
	}

	MiniMC::VMT::Feasibility check () const {
	  MiniMC::Support::SubProgresSenderClearer clear {std::string {"SMT-solving"}};
	  if (_cachedVer == MiniMC::VMT::Feasibility::Unknown) {
	    switch (solver.check_sat()) {
	    case SMTLib::Result::Satis:
	      
	      _cachedVer = MiniMC::VMT::Feasibility::Feasible;
	      break;
	     case SMTLib::Result::NSatis:
	      _cachedVer = MiniMC::VMT::Feasibility::Infeasible;
	      break; 
	    default:
	      _cachedVer = MiniMC::VMT::Feasibility::Unknown;
	    }
	  }
	  return _cachedVer;
	}
	
	MiniMC::Model::Constant_ptr eval (const Value& v) const {
	  return Value::visit(MiniMC::Support::Overload {
	    [this](Value::Memory& memory) ->MiniMC::Model::Constant_ptr {
	      try {
	        MiniMC::Model::MemoryConstantBuilder builder;
	        for (const auto& allocation : memory.getBlock()) {
	          auto pointerBits = std::get<SMTLib::bitvector>(
	              solver.getModelValue(translator.Translate(*allocation.pointer)));
	          if (pointerBits.size() != MiniMC::Model::Type_trait<MiniMC::Model::TypeID::Pointer>::bitwidth()) {
	            throw MiniMC::Support::Exception("Invalid symbolic allocation pointer width");
	          }

	          MiniMC::Model::pointer_t pointer = MiniMC::Model::pointer_t::makeNullPointer();
	          MiniMC::Model::offset_t offset{0};
	          MiniMC::Model::base_t base{0};
	          MiniMC::Model::seg_t segment{0};
	          auto pointerIter = MiniMC::Support::SMT::extract(pointerBits.begin(), offset);
	          pointerIter = MiniMC::Support::SMT::extract(pointerIter, base);
	          MiniMC::Support::SMT::extract(pointerIter, segment);
	          pointer.offset = offset;
	          pointer.base = base;
	          pointer.segment = segment;

	          auto sizeBits = std::get<SMTLib::bitvector>(
	              solver.getModelValue(translator.Translate(*allocation.size)));
	          if (sizeBits.size() != MiniMC::Model::Type_trait<MiniMC::Model::TypeID::I64>::bitwidth()) {
	            throw MiniMC::Support::Exception("Invalid symbolic allocation size width");
	          }
	          MiniMC::BV64 allocationSize{0};
	          MiniMC::Support::SMT::extract(sizeBits.begin(), allocationSize);
	          if constexpr (sizeof(std::size_t) < sizeof(MiniMC::BV64)) {
	            if (allocationSize > std::numeric_limits<std::size_t>::max()) {
	              throw MiniMC::Support::Exception("Symbolic allocation is too large to materialize");
	            }
	          }

	          MiniMC::Util::Array contents{static_cast<std::size_t>(allocationSize)};
	          for (std::size_t i = 0; i < contents.getSize(); ++i) {
	            TypecheckedExpressionBuilder loadBuilder;
	            loadBuilder << memory.getMemoryValue() << MiniMC::Model::Pointer::make(pointer);
	            if (i != 0) {
	              loadBuilder << MiniMC::Model::I64Integer::make(static_cast<MiniMC::BV64>(i));
	              loadBuilder.PtrAdd();
	            }
	            loadBuilder << MiniMC::Model::I8Type::get();
	            loadBuilder.Load();

	            auto byteBits = std::get<SMTLib::bitvector>(
	                solver.getModelValue(translator.Translate(*loadBuilder.get())));
	            if (byteBits.size() != MiniMC::Model::Type_trait<MiniMC::Model::TypeID::I8>::bitwidth()) {
	              throw MiniMC::Support::Exception("Invalid symbolic memory byte width");
	            }
	            MiniMC::Support::SMT::extractByte(byteBits.begin(), contents.get_direct_access()[i]);
	          }
	          builder.addEntry(pointer, std::move(contents));
	        }
	        return builder.build();
	      } catch (const SMTLib::Exception& e) {
	        throw MiniMC::Support::Exception(std::string("Failed to materialize symbolic memory: ") + e.what());
	      }
	    },
	    [this](const Value::I8& scalar) ->MiniMC::Model::Constant_ptr {
	      try {
	        auto translated = translator.Translate(*scalar.getExpr());
	        auto val = solver.getModelValue(translated);
	        auto ires = std::get<SMTLib::bitvector>(val);
	        MiniMC::BV8 res;
	        MiniMC::Support::SMT::extractByte(ires.begin(), res);
	        return MiniMC::Model::I8Integer::make(res);
	      } catch(const SMTLib::Exception& e) {
	        throw MiniMC::Support::Exception(std::string("Failed to evaluate symbolic I8 value: ") + e.what());
	      }
	    },
	    [this](const Value::I16& scalar) ->MiniMC::Model::Constant_ptr {
	      try {
	        auto translated = translator.Translate(*scalar.getExpr());
	        auto val = solver.getModelValue(translated);
	        auto ires = std::get<SMTLib::bitvector>(val);
	        MiniMC::BV16 res;
	        MiniMC::Support::SMT::extract(ires.begin(), res);
	        return MiniMC::Model::I16Integer::make(res);
	      } catch(const SMTLib::Exception& e) {
	        throw MiniMC::Support::Exception(std::string("Failed to evaluate symbolic I16 value: ") + e.what());
	      }
	    },
	    [this](const Value::I32& scalar) ->MiniMC::Model::Constant_ptr {
	      try {
	        auto translated = translator.Translate(*scalar.getExpr());
	        auto val = solver.getModelValue(translated);
	        auto ires = std::get<SMTLib::bitvector>(val);
	        MiniMC::BV32 res{0};
	        MiniMC::Support::SMT::extract(ires.begin(), res);
	        return MiniMC::Model::I32Integer::make(res);
	      } catch(const SMTLib::Exception& e) {
	        throw MiniMC::Support::Exception(std::string("Failed to evaluate symbolic I32 value: ") + e.what());
	      }
	    },
	    [this](const Value::I64& scalar) ->MiniMC::Model::Constant_ptr {
	      try {
	        auto translated = translator.Translate(*scalar.getExpr());
	        auto val = solver.getModelValue(translated);
	        auto ires = std::get<SMTLib::bitvector>(val);
	        MiniMC::BV64 res;
	        MiniMC::Support::SMT::extract(ires.begin(), res);
	        return MiniMC::Model::I64Integer::make(res);
	      } catch(const SMTLib::Exception& e) {
	        throw MiniMC::Support::Exception(std::string("Failed to evaluate symbolic I64 value: ") + e.what());
	      }
	    },
	    [this](const Value::Pointer& scalar) ->MiniMC::Model::Constant_ptr {
	      try {
	        auto translated = translator.Translate(*scalar.getExpr());
	        auto val = solver.getModelValue(translated);
	        auto ires = std::get<SMTLib::bitvector>(val);
	        MiniMC::Model::pointer_t res = MiniMC::Model::pointer_t::makeNullPointer();
	        decltype(res.segment) seg{0};
	        decltype(res.offset) offset{0};
	        decltype(res.base) base{0};
	        auto iter = MiniMC::Support::SMT::extract(ires.begin(), offset);
	        iter = MiniMC::Support::SMT::extract(iter, base);
	        MiniMC::Support::SMT::extract(iter, seg);
	        res.segment = seg;
	        res.base = base;
	        res.offset = offset;
	        return MiniMC::Model::Pointer::make(res);
	      } catch(const SMTLib::Exception& e) {
	        throw MiniMC::Support::Exception(std::string("Failed to evaluate symbolic pointer value: ") + e.what());
	      }
	    },
	    [this](const Value::Pointer32& scalar) ->MiniMC::Model::Constant_ptr {
	      try {
	        auto translated = translator.Translate(*scalar.getExpr());
	        auto val = solver.getModelValue(translated);
	        auto ires = std::get<SMTLib::bitvector>(val);
	        MiniMC::Model::pointer32_t res = MiniMC::Model::pointer32_t::makeNullPointer();
	        decltype(res.segment) seg{0};
	        decltype(res.offset) offset{0};
	        decltype(res.base) base{0};
	        auto iter = MiniMC::Support::SMT::extract(ires.begin(), offset);
	        iter = MiniMC::Support::SMT::extract(iter, base);
	        MiniMC::Support::SMT::extract(iter, seg);
	        res.segment = seg;
	        res.base = base;
	        res.offset = offset;
	        return MiniMC::Model::Pointer32::make(res);
	      } catch(const SMTLib::Exception& e) {
	        throw MiniMC::Support::Exception(std::string("Failed to evaluate symbolic 32-bit pointer value: ") + e.what());
	      }
	    },
	    [this](const Value::Bool& scalar) ->MiniMC::Model::Constant_ptr {
	      try {
	        auto translated = translator.Translate(*scalar.getExpr());
	        auto val = solver.getModelValue(translated);
	        return MiniMC::Model::Bool::make(std::get<bool>(val));
	      } catch(const SMTLib::Exception& e) {
	        throw MiniMC::Support::Exception(std::string("Failed to evaluate symbolic boolean value: ") + e.what());
	      }
	    },
	    [this](const Value::Aggregate& scalar) ->MiniMC::Model::Constant_ptr {
	      const auto size = scalar.getExpr()->getType()->getSize();
	      try {
	        auto translated = translator.Translate(*scalar.getExpr());
	        auto val = solver.getModelValue(translated);
	        MiniMC::Util::Array res{size};
	        auto aggrres = std::get<SMTLib::bitvector>(val);
	        auto iter = aggrres.begin();
	        for (size_t i = 0; i < size; i++) {
	          MiniMC::BV8 buf;
	          iter = MiniMC::Support::SMT::extractByte(iter, buf);
	          res.get_direct_access()[i] = buf;
	        }
	        return MiniMC::Model::AggregateConstant::make(std::move(res));
	      } catch(const SMTLib::Exception& e) {
	        throw MiniMC::Support::Exception(std::string("Failed to evaluate symbolic aggregate value: ") + e.what());
	      }
	    }
	  }, v);
	  
	}
      private:
	SMTLib::Context_ptr context;
	SMTLib::Solver& solver;
	MiniMC::Support::SMT::Translator translator;
	mutable MiniMC::VMT::Feasibility _cachedVer {MiniMC::VMT::Feasibility::Unknown};
      };

      class ValueDefinition  {
      public:
	using Val = Value;
	Operations ops () const {return Operations{};}
	MemoryOps memops () const {return MemoryOps{};}
	ConstraintSolver solver () const  {return ConstraintSolver{};}
	ConstraintSolver solver (MiniMC::VMT::SolverOptions opt) const  {return ConstraintSolver{opt.context};}
	
      };
      
    }
  }
}

#endif 
