#ifndef _VARIABLE__
#define _VARIABLE__

#include "minimc/hash/hashing.hpp"
#include "minimc/model/types.hpp"
#include "minimc/model/symbol.hpp"

#include "minimc/support/exceptions.hpp"
#include "minimc/support/overload.hpp"
#include "minimc/host/types.hpp"
#include "minimc/model/array.hpp"
#include "minimc/model/registers.hpp"
#include "minimc/io/ostream.hpp"
#include <algorithm>
#include <limits>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>
#include <ranges>
#include <experimental/array>
#include <stack>
#include <type_traits>


namespace MiniMC {
    
  namespace Model {

    enum class PointerSegments : BV8 {
      Heap,
      Location,
      Function
    };

    inline std::ostream& operator<<(std::ostream& os, PointerSegments p) {
      switch (p) {
      case PointerSegments::Heap:
	return os << std::string ("H");
      case PointerSegments::Location:
        return os << std::string ("L");
      case PointerSegments::Function:
        return os << std::string ("F");
      default:
        return os << std::string ("?");
      }
    }

    inline MiniMC::IO::ostream& operator<<(MiniMC::IO::ostream& os, PointerSegments p) {
      switch (p) {
      case PointerSegments::Heap:
	return os << std::string ("H");
      case PointerSegments::Location:
        return os << std::string ("L");
      case PointerSegments::Function:
        return os << std::string ("F");
      default:
        return os << std::string ("?");
      }
    }
    
  using seg_t = BV16;//decltype(pointer_t::segment);
  using base_t = BV16;//decltype(pointer_t::base);
  using func_t = base_t;
  using proc_t = base_t;
  using offset_t = BV32; // decltype(pointer_t::offset);
  using memory_space_t = BV8;


    
        
    
    template<typename seg_t>  requires (sizeof (seg_t) >= sizeof (std::underlying_type_t<PointerSegments>))
    struct ProvenanceHelper {
      ProvenanceHelper(seg_t t) : segment(t) {}

      ProvenanceHelper(PointerSegments psegment, memory_space_t memspace) {
	if constexpr (sizeof (seg_t) > sizeof (std::underlying_type_t<PointerSegments>)) {
          segment = static_cast<std::underlying_type_t<PointerSegments>>(psegment) | ((static_cast<seg_t>(memspace)) << sizeof(PointerSegments) * 8);
        } else {
	  segment = static_cast<std::underlying_type_t<PointerSegments>>(psegment);
	}
      }


      PointerSegments pointer_segment() {
        if constexpr (sizeof (seg_t) > sizeof (std::underlying_type_t<PointerSegments>)) 
	  return static_cast<PointerSegments> (segment & ~(std::underlying_type_t<PointerSegments>{0}));
        else
          return static_cast<PointerSegments> (segment);
      }
      
      memory_space_t memspace() {
	if constexpr (sizeof (seg_t) > sizeof (std::underlying_type_t<PointerSegments>))
          return static_cast<memory_space_t> (segment >> (sizeof(PointerSegments) * 8));
        else
          return 0;
      }

      operator seg_t() const {return segment;}
      
      seg_t segment;
    };
    
    template <typename seg_t = BV16,
            typename base_t = BV16,
            typename offset_t = BV32,
            typename Ptrbv = BV64>
  struct __attribute__((packed)) pointer_struct {
    using SegT = seg_t;
    using BaseT = base_t;
    using OffsetT = offset_t;
    
    //Used for identifying if the pointer is a
    // data pointer
    // location pointer
    // function pointer
    seg_t segment{0};
    //base pointer
    //for function and location pointers base is the function_id
    base_t base{0};
    // offset into base_object
    //for function pointer offset must be zero
    //for location pointer offset is the location inside the function jumped to
    offset_t offset{0};
    using PtrBV = Ptrbv;
    pointer_struct() {}
    pointer_struct (seg_t seg, base_t base, offset_t off) : segment(seg),base(base),offset(off) {}
    pointer_struct (const pointer_struct& oth)  = default;
    
    pointer_struct add (offset_t off) const  {
      return pointer_struct {segment,base,offset+off};
    }

    pointer_struct sub (offset_t off) const  {
      return pointer_struct {segment,base,offset-off};
    }
    
    bool is_null () const {return base == 0 && segment == 0 && offset == 0;}

    PointerSegments getSegment() const {
      if constexpr (sizeof(seg_t) > 1) {
        return static_cast<PointerSegments>(segment & 0xFF);
      }
      return static_cast<PointerSegments>(segment);
    }

    memory_space_t getMemorySpaceId() const {
      /*if constexpr (sizeof(seg_t) > 1) {
        return static_cast<memory_space_t>(segment >> 8);
      }
      return 0;*/
      return ProvenanceHelper<seg_t> {segment}.memspace();
    }

    void setMemorySpaceId(memory_space_t id) {
      if constexpr (sizeof(seg_t) > 1) {
        segment = static_cast<seg_t>((segment & 0xFF) | (static_cast<seg_t>(id) << 8));
      }
     
    }

    static auto makeFunctionPointer (func_t f) {
      pointer_struct<seg_t,base_t,offset_t,Ptrbv> ptr{};
      ptr.segment = static_cast<decltype(ptr.segment)> (PointerSegments::Function);
      ptr.base = f;
      ptr.offset = 0;
      return ptr;
    }

    static auto makeLocationPointer (func_t f,offset_t o) {
      pointer_struct<seg_t,base_t,offset_t,Ptrbv> ptr{};
      ptr.segment = static_cast<decltype(ptr.segment)> (PointerSegments::Location);
      ptr.base = f;
      ptr.offset = o;
      return ptr;
    }

    static auto makeHeapPointer (base_t f,offset_t o, memory_space_t memory_space = 0) {
      pointer_struct<seg_t,base_t,offset_t,Ptrbv> ptr{};
      //ptr.segment = static_cast<decltype(ptr.segment)> (PointerSegments::Heap);
      //ptr.setMemorySpaceId(memory_space);
      ptr.segment = ProvenanceHelper<seg_t> {PointerSegments::Heap,memory_space};
      ptr.base = f;
      ptr.offset = o;
      return ptr;
    }

    
    static auto makeNullPointer () {
      pointer_struct<seg_t,base_t,offset_t,Ptrbv> ptr{};
      ptr.segment = 0;
      ptr.base = 0;
      ptr.offset = 0;
      return ptr;
    }

    MiniMC::Hash::hash_t hash ()  const {
      MiniMC::Hash::Hasher hash{};
      hash << segment << base << offset;
      return hash;
    }
      
  };
  

  
  
  
  using pointer64_t = pointer_struct<BV16,BV16,BV32,BV64>;
  using pointer32_t = pointer_struct<BV8,BV8,BV16,BV32>;

  using pointer_t = pointer64_t;
  

  

  inline bool operator==(const pointer_t& l, const pointer_t& r) {
    return l.segment == r.segment &&
           l.base == r.base &&
           l.offset == r.offset;
  }

  
  template<typename T>
  struct is_pointer : public std::false_type {};

  template<>
  struct is_pointer<pointer32_t> : public std::true_type {};

  template<>
  struct is_pointer<pointer64_t> : public std::true_type {};
    
  
  template<typename T>
  constexpr bool is_pointer_v = is_pointer<T>::value;

  template<class P>
  bool is_null(const P& t) requires (is_pointer_v<P>) {
    return t.segment == 0 &&
           t.base == 0 &&
           t.offset == 0;
  }

  inline func_t getFunctionId(const pointer_t& p) {
    return p.base;
  }
  
  inline base_t getBase(const pointer_t& p) {
    return p.base;
  }
  
  inline offset_t getOffset(const pointer_t& p) {
    return p.offset;
  }
  
  template <class T, class P>
  T& operator<<(T& os, const P& p)  requires (is_pointer_v<P>) {
    if (is_null(p)) {
      return os << std::string("nullptr", 7);
    }
    os << p.getSegment();
    if (p.getMemorySpaceId() != 0) {
      os << "@" << static_cast<unsigned>(p.getMemorySpaceId());
    }
    return os << "(" << static_cast<int64_t>(p.base) << "+" << p.offset << ")";
  }
    
    
    
    
    
    using type_id_t = MiniMC::BV8;
    const type_id_t untyped = std::numeric_limits<type_id_t>::max();
    
    
    /**
     *
     * Abstract representation of values in MiniMC.
     * A Value is associated to Type, and be either Variables or Constants.
     * Values can also be local or global to a given function.
     */
    
    class Value : public std::enable_shared_from_this<Value>{
    public:
      virtual ~Value() {}
      const Type_ptr& getType() const { return type; }
      void setType(const Type_ptr& t) { type = t; }
      virtual bool isConstant() const { return false; }
      
      virtual std::ostream& output(std::ostream& os) const = 0;
      virtual MiniMC::IO::ostream& output(MiniMC::IO::ostream& os) const = 0;
      
      const std::string string_repr() const {
        std::stringstream str;
        this->output(str);
        return str.str();
      }
      
      operator std::string() const {
        return this->string_repr();
      }

      template<class T>
      T& as ();

      template<class T>
      const T& as () const;

      type_id_t type_t() const { return val_type; }
    protected:
      Value(type_id_t v) : val_type(v) {}
      
      std::ostream& outputType (std::ostream& os) const {
	if (type)
	  return os << *type;
	else
	  return os;
      }

      MiniMC::IO::ostream& outputType (MiniMC::IO::ostream& os) const {
	if (type)
	  return os << *type;
	else
	  return os;
      }
      
    private:

      Type_ptr type;
      type_id_t val_type;
    };

    inline std::ostream& operator<<(std::ostream& os, const Value& v) {
      return v.output(os);
    }

    using Value_ptr = std::shared_ptr<Value>;
    
    template<class T,class... Args>
    Value_ptr makeExpr (Args... args) {
      return std::make_shared<T> (std::forward<Args> (args)...);
    }
    
    class Constant : public Value {
    public:
      virtual ~Constant() {}
      bool isConstant() const override { return true; }
      virtual std::size_t getSize() const { return 0; }
      virtual bool isInteger() const { return false; }
      virtual bool isPointer() const { return false; }
      virtual bool isAggregate() const { return false; }
      virtual bool isBool() const { return false; }
      virtual bool isMemory() const { return false; }
      virtual bool isUndef() const { return false; }
    protected:
      Constant(type_id_t val) : Value(val) {}
      
    };

    using Constant_ptr = std::shared_ptr<Constant>;
    
    
    class Undef : public Constant {
    public:
      static Constant_ptr make (Type_ptr ty) {return Constant_ptr(new Undef(ty));}
      Undef(Type_ptr type);
      virtual bool isUndef() const override { return true; }
      virtual std::ostream& output(std::ostream& os) const override {
        os << "<Undef ";
	return outputType (os) <<  ">";
      }
      virtual MiniMC::IO::ostream& output(MiniMC::IO::ostream& os) const override {
        os << "<Undef ";
	return outputType (os) <<  ">";
      }
    };

    using Constant_ptr = std::shared_ptr<Constant>;

    class ConstantFactory64;

    template <typename T, bool is_bool = false>
    class TConstant : public Constant {
    public:
      static std::shared_ptr<TConstant<T,is_bool>> make (T t) { return std::shared_ptr<TConstant<T,is_bool>>{new TConstant<T,is_bool> (t)};}
      virtual ~TConstant () {}
      T getValue() const {
        return value;
      }

      std::size_t getSize() const override { return sizeof(T); }

      bool isBool() const override { return is_bool; }
      bool isInteger() const override { return std::is_integral_v<T>; }
      bool isPointer() const override {
        return MiniMC::Model::is_pointer_v<T>;
      }
      
      std::ostream& output(std::ostream& os) const override {
	std::ostream copy (os.rdbuf());
	if constexpr (std::is_integral_v<T>) {
	  MiniMC::BV64 val = value;
	  copy << std::showbase << std::hex ;
	  copy << "<" <<  val << " ";
	}
	else {
	  copy << "<" <<  value << " ";
	}
	return outputType (os) << ">";
      }

      MiniMC::IO::ostream& output(MiniMC::IO::ostream& os) const override {
	if constexpr (std::is_integral_v<T>) {
	  MiniMC::BV64 val = value;
	  //os << std::showbase << std::hex ;
	  os << "<" <<  val << " ";
	}
	else {
	  os << "<" <<  value << " ";
	}
	return outputType (os) << ">";
      }
      
      
      TConstant(T val);

      using underlying_type = T;
      
    private:
      Type_ptr _inner_type ();
      T value;
    };
    

    class SymbolicConstant : public Constant {
    public:
      static Constant_ptr make (MiniMC::Model::Symbol val) {return Constant_ptr{new SymbolicConstant (val)};}
      SymbolicConstant(MiniMC::Model::Symbol val);
      virtual ~SymbolicConstant () {}
      auto getValue() const {
        return symbol;
      }
      
      std::size_t getSize() const override { return sizeof(symbol); }
      
      bool isBool() const override { return false; }
      bool isInteger() const override { return false; }
      bool isPointer() const override {return false;  }
      
      std::ostream& output(std::ostream& os) const override {
	std::ostream copy (os.rdbuf());
	copy << "<" <<  symbol << " ";
	return outputType (os) << ">";
      }

      MiniMC::IO::ostream& output(MiniMC::IO::ostream& os) const override {
	os << "<" <<  symbol << " ";
	return outputType (os) << ">";
      }

    private:
      MiniMC::Model::Symbol symbol;
    };

    struct HeapEntry {
      HeapEntry(MiniMC::Model::pointer_t baseobj,
		MiniMC::Util::Array&& arr) : baseobj(baseobj), arr(std::move(arr)) {}
      auto& getBasePtr() const { return baseobj; };
      auto& getArr() const { return arr; };
      
      MiniMC::Model::pointer_t baseobj;
      MiniMC::Util::Array arr;
    };

    class MemoryConstant : public Constant {
    public:
      static Constant_ptr make (std::span<HeapEntry> entries) {return  Constant_ptr(new MemoryConstant (std::move(entries)));}
      MemoryConstant (std::span<HeapEntry> entries);
      bool isMemory () const override {return true;}
      auto& getEntries () const {return entries;}
      auto getEntries() { return std::span<HeapEntry>{entries}; }
      virtual std::ostream& output(std::ostream& os) const {
	MiniMC::Support::STDEncode encoder;
        for (auto& e : entries) {
	  os << e.baseobj << ": " << encoder.encode(e.arr.get_direct_access ()) << "\n";
	}
	return os;
      }
      virtual MiniMC::IO::ostream& output(MiniMC::IO::ostream& os) const {
	MiniMC::Support::STDEncode encoder;
        for (auto& e : entries) {
	  os << e.baseobj << ": " << encoder.encode(e.arr.get_direct_access ()) << "\n";
	}
	return os;
      }
    private:
      std::vector<HeapEntry> entries;
    };

    class MemoryConstantBuilder {
    public: 
      auto& addEntry(MiniMC::Model::pointer_t ptr,
                     MiniMC::Util::Array arr) {
	entries.emplace_back (ptr,std::move(arr));
	return *this;
      }

      auto build () {return MemoryConstant::make(entries);}
      
    private:
      std::vector<HeapEntry> entries;
    };
    
    using aggr_input = std::vector<Constant_ptr>;
    
    
    /**
     * Class for representing binary blobs which are useful when having to represent constant arrays/structs.
     *
     */
    class AggregateConstant : public Constant {
    public:
      static Constant_ptr make (MiniMC::Util::Array&& arr) {return  Constant_ptr(new AggregateConstant (std::move(arr)));}
      AggregateConstant(MiniMC::Util::Array&& arr);
      
      auto& getData () const  {return data;}
      
      virtual bool isAggregate() const override { return true; }

      std::size_t getSize() const override { return data.getSize (); }

      virtual std::ostream& output(std::ostream& os) const override {
        MiniMC::Support::STDEncode encoder;
        os << "< $" << encoder.encode(data.get_direct_access ()) << "$ ";
	return outputType (os) << ">";
      
      }

      virtual MiniMC::IO::ostream& output(MiniMC::IO::ostream& os) const override {
        MiniMC::Support::STDEncode encoder;
        os << "< $" << encoder.encode(data.get_direct_access ()) << "$ ";
	return outputType (os) << ">";
      
      }
      
    private:
      MiniMC::Util::Array data;
    };
    
    struct AggregateConstantBuilder {

      Constant_ptr build ();
      auto& operator<< (Constant_ptr constant) {constants.push_back (constant); return *this;}
    private:
      std::vector<Constant_ptr> constants;
    };
    
    
    using InstructionArgument = std::variant<Value_ptr, Register_ptr>;


    
        
    
    
 
    
    
  } // Namespace Model
} // namespace MiniMC

#include "minimc/model/expr.inc"

    

#endif
