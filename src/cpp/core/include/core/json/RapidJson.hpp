/*
 * RapidJson.hpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef CORE_JSON_RAPID_JSON_HPP
#define CORE_JSON_RAPID_JSON_HPP

#define RAPIDJSON_HAS_STDSTRING 1

#include <map>
#include <set>
#include <string>
#include <vector>
#include <iosfwd>

#include <core/Error.hpp>
#include <core/Log.hpp>

#include <boost/type_traits/is_same.hpp>
#include <boost/optional.hpp>
#include <boost/weak_ptr.hpp>

#include <core/json/rapidjson/document.h>
#include <core/json/rapidjson/rapidjson.h>

namespace rstudio {
namespace core {
namespace rapid_json {

// alias json_spirit type constants
extern rapidjson::Type ObjectType;
extern rapidjson::Type ArrayType;
extern rapidjson::Type StringType;
extern rapidjson::Type TrueType;
extern rapidjson::Type FalseType;
extern rapidjson::Type NumberType;
extern rapidjson::Type NullType;

class ValueWrapper
{
public:
   ValueWrapper() :
      pAllocator_(get_allocator()),
      pValue_(new rapidjson::Document(pAllocator_.get())),
      needDelete_(true)
   {
   }

   virtual ~ValueWrapper()
   {
      freeValue();
   }

   ValueWrapper(const ValueWrapper& other) :
      ValueWrapper()
   {
      copy(other);
   }

   ValueWrapper(ValueWrapper&& other) :
      ValueWrapper()
   {
      move(std::move(other));
   }

   ValueWrapper(rapidjson::Document& value) :
      pAllocator_(get_allocator()),
      pValue_(&value),
      needDelete_(false)
   {
   }

   ValueWrapper& operator=(const ValueWrapper& other)
   {
      copy(other);
      return *this;
   }

   ValueWrapper& operator=(ValueWrapper&& other)
   {
      move(std::move(other));
      return *this;
   }

   typedef rapidjson::MemoryPoolAllocator<rapidjson::CrtAllocator> Allocator;
   static thread_local boost::weak_ptr<Allocator> s_allocator;
   static boost::shared_ptr<Allocator> get_allocator()
   {
      // in rapidjson, all values that are associated
      // with one another (e.g. the values that make up a json "document")
      // must share an allocator object for heap allocations
      // to ensure that the json can properly be serialized
      //
      // create a thread-local static allocator that will be used by
      // all json instances within this thread, destroying it
      // when there are no more references to reclaim allocated heap memory
      // as rapidjson memory allocators never free until destroyed
      //
      // allocator must be thread-local becacuse it is not thread-safe
      if (boost::shared_ptr<Allocator> pAllocator = s_allocator.lock())
      {
         return pAllocator;
      }
      else
      {
         boost::shared_ptr<Allocator> pAlloc(new Allocator());
         s_allocator = pAlloc;
         return pAlloc;
      }
   }

   bool parse(const std::string& input)
   {
      return !get_impl().Parse(input.c_str()).HasParseError();
   }

   rapidjson::Document& get_impl() const { return *pValue_; }

protected:
   boost::shared_ptr<rapidjson::MemoryPoolAllocator<> > pAllocator_;
   rapidjson::Document* pValue_;

private:
   void copy(const ValueWrapper& other)
   {
      // full copy of the other generic value object
      get_impl().CopyFrom(other.get_impl(), *pAllocator_);
   }

   void move(ValueWrapper&& other)
   {
      // rapidjson copy is a move operation
      // only move the underlying value (and none of the document members)
      // because we do not want to move the allocators (as they are the same and rapidjson cannot handle this)
      static_cast<rapidjson::Value&>(get_impl()) = static_cast<rapidjson::Value&>(other.get_impl());
   }

   void freeValue()
   {
      if (needDelete_)
      {
         delete pValue_;
         needDelete_ = false;
      }
   }

   bool needDelete_;
};

class Value : public ValueWrapper
{
public:
   class Object;
   class Array;

   Value() :
      ValueWrapper()
   {
   }

   Value(const ValueWrapper& other) :
      ValueWrapper(other)
   {
   }

   Value(ValueWrapper&& other) :
      ValueWrapper(std::move(other))
   {
   }

   Value(rapidjson::Document& doc) :
      ValueWrapper(doc)
   {
   }

   Value(const char* value) :
      ValueWrapper()
   {
      // copy string into document-allocated buffer
      get_impl().SetString(value, *pAllocator_);
   }

   Value(const std::string& value) :
      ValueWrapper()
   {
      // copy string into document-allocated buffer
      get_impl().SetString(value, *pAllocator_);
   }

   Value(bool value) :
      ValueWrapper()
   {
      get_impl().SetBool(value);
   }

   Value(int value) :
      ValueWrapper()
   {
      get_impl().SetInt(value);
   }

   Value(int64_t value) :
      ValueWrapper()
   {
      get_impl().SetInt64(value);
   }

   Value(uint64_t value) :
      ValueWrapper()
   {
      get_impl().SetUint64(value);
   }

   Value(double value) :
      ValueWrapper()
   {
      get_impl().SetDouble(value);
   }

   Value& operator=(const ValueWrapper& other)
   {
      ValueWrapper::operator=(other);
      return *this;
   }

   Value& operator=(ValueWrapper&& other)
   {
      ValueWrapper::operator=(std::move(other));
      return *this;
   }

   bool operator==(const Value& other) const
   {
      return get_impl() == other.get_impl();
   }

   rapidjson::Type type() const
   {
      return get_impl().GetType();
   }

   bool is_uint64() const
   {
      return get_impl().IsUint64();
   }

   bool is_null() const
   {
      return get_impl().IsNull();
   }

   const char* get_str() const
   {
      return get_impl().GetString();
   }

   Object get_obj() const
   {
      return Object(get_impl());
   }

   Array get_array() const
   {
      return Array(get_impl());
   }

   bool get_bool() const
   {
      return get_impl().GetBool();
   }

   int get_int() const
   {
      return get_impl().GetInt();
   }

   int64_t get_int64() const
   {
      return get_impl().GetInt64();
   }

   uint64_t get_uint64() const
   {
      return get_impl().GetUint64();
   }

   double get_real() const
   {
      return get_impl().GetDouble();
   }

   template< typename T > T get_value() const;

   class Object : public ValueWrapper
   {
   public:
      Object() :
         ValueWrapper()
      {
         get_impl().SetObject();
      }

      Object(const Object& other) :
         ValueWrapper(other)
      {
      }

      Object(rapidjson::Document& doc) :
         ValueWrapper(doc)
      {
      }

      Object(Object&& other) :
         ValueWrapper(std::move(other))
      {
      }

      Object& operator=(const Object& other)
      {
         ValueWrapper::operator=(other);
         return *this;
      }

      Object& operator=(Object&& other)
      {
         ValueWrapper::operator=(std::move(other));
         return *this;
      }

      Value operator[](const std::string& name) const
      {
         rapidjson::Document& impl = get_impl();

         auto memberIter = impl.FindMember(name);
         if (memberIter == impl.MemberEnd())
         {
            // member does not yet exist - create it
            rapidjson::Value nameValue(name.c_str(), *pAllocator_);
            impl.AddMember(nameValue, rapidjson::Document(), *pAllocator_);

            memberIter = impl.FindMember(name);
         }

         return Value(static_cast<rapidjson::Document&>(memberIter->value));
      }

      class Member
      {
      public:
         friend class Object;
         const std::string& name() const { return name_; }
         Value value() const { return wrapper_; }

      private:
         Member() {}
         Member(const std::string& name, ValueWrapper value) :
            name_(name), wrapper_(value) {}

         std::string name_;
         ValueWrapper wrapper_;
      };

      friend class iterator;
      class iterator: public std::iterator<std::bidirectional_iterator_tag,   // iterator_category
                                           Member,                            // value_type
                                           long,                              // difference_type
                                           const Member*,                     // pointer
                                           Member>                            // reference
      {
      public:
         friend class Object;

         explicit iterator(Object& parent, long num = 0) :
            parent_(parent), num_(num) {}

         iterator(const iterator& other) :
            parent_(other.parent_), num_(other.num_) {}

         iterator& operator=(const iterator& other)
         {
            parent_ = other.parent_;
            num_ = other.num_;
            return *this;
         }

         iterator& operator++()
         {
            if (num_ < parent_.get_impl().MemberCount())
               ++num_;

            return *this;
         }

         iterator operator++(int)
         {
            iterator retval = *this;
            ++(*this);
            return retval;
         }

         bool operator==(iterator other) const
         {
            return num_ == other.num_;
         }

         bool operator!=(iterator other) const
         {
            return !(*this == other);
         }

         reference operator*() const
         {
            if (num_ >= parent_.get_impl().MemberCount())
               return Member();

            auto iter = parent_.get_impl().MemberBegin() + num_;
            return Member(iter->name.GetString(), ValueWrapper(static_cast<rapidjson::Document&>(iter->value)));
         }

      private:
         Object& parent_;
         long num_;
      };

      iterator find(const std::string& name) const
      {
         auto iter = get_impl().FindMember(name);
         if (iter == get_impl().MemberEnd())
            return end();

         return iterator(const_cast<Object&>(*this), iter - get_impl().MemberBegin());
      }

      iterator begin() const { return iterator(const_cast<Object&>(*this), 0); }
      iterator end() const { return iterator(const_cast<Object&>(*this), size()); }

      bool erase(const std::string& name)
      {
         return get_impl().EraseMember(name);
      }

      iterator erase(const iterator& iter)
      {
         rapidjson::Value::Object::ConstMemberIterator citer = get_impl().MemberBegin() + iter.num_;
         return iterator(*this, get_impl().EraseMember(citer) - get_impl().MemberBegin());
      }

      void clear()
      {
         get_impl().SetObject();
      }

      size_t size() const
      {
         return get_impl().MemberCount();
      }

      void insert(const Member& member)
      {
         (*this)[member.name()] = member.value();
      }

      bool empty() const
      {
         return get_impl().ObjectEmpty() == 0;
      }

      bool contains(const std::string& name) const
      {
         return get_impl().HasMember(name);
      }
   };

   class Array : public ValueWrapper
   {
   public:
      Array() :
         ValueWrapper()
      {
         get_impl().SetArray();
      }

      Array(rapidjson::Document& doc) :
         ValueWrapper(doc)
      {
      }

      Array(const Array& other) :
         ValueWrapper(other)
      {
      }

      Array(Array&& other) :
         ValueWrapper(std::move(other))
      {
      }

      Array& operator=(const Array& other)
      {
         ValueWrapper::operator=(other);
         return *this;
      }

      Array& operator=(Array&& other)
      {
         ValueWrapper::operator=(std::move(other));
         return *this;
      }

      Value operator[](size_t index) const
      {
         rapidjson::Value& value = get_impl()[index];
         return Value(static_cast<rapidjson::Document&>(value));
      }

      class iterator: public std::iterator<std::bidirectional_iterator_tag,   // iterator_category
                                           Value,                             // value_type
                                           long,                              // difference_type
                                           const Value*,                      // pointer
                                           Value>                             // reference
      {
      public:
         explicit iterator(const Array& parent, long num = 0) :
            parent_(parent), num_(num) {}

         iterator& operator++()
         {
            if (num_ < parent_.get_impl().Size())
               ++num_;

            return *this;
         }

         iterator operator++(int)
         {
            iterator retval = *this;
            ++(*this);
            return retval;
         }

         bool operator==(iterator other) const
         {
            return num_ == other.num_;
         }

         bool operator!=(iterator other) const
         {
            return !(*this == other);
         }

         reference operator*() const
         {
            if (num_ >= parent_.get_impl().Size())
               return Value();

            auto iter = parent_.get_impl().Begin() + num_;
            return Value(static_cast<rapidjson::Document&>(*iter));
         }

      private:
         const Array& parent_;
         long num_;
      };

      iterator begin() const { return iterator(*this, 0); }
      iterator end() const { return iterator(*this, get_impl().Size()); }

      void push_back(const Value& value)
      {
         get_impl().PushBack(value.get_impl(), *pAllocator_);
      }

      void clear()
      {
         get_impl().Clear();
      }

      size_t size() const
      {
         return get_impl().Size();
      }

      bool empty() const
      {
         return get_impl().Empty();
      }

      Value at(size_t pos) const
      {
         return (*this)[pos];
      }

      Value front() const
      {
         return (*this)[0];
      }
   };
};

typedef Value::Array Array;
typedef Value::Object Object;
typedef Value::Object::Member Member;

template <typename T>
bool isType(const Value& value) 
{ 
   if (value.is_null())
      return false;
   else if (boost::is_same<T, Object>::value)
      return value.type() == ObjectType;
   else if (boost::is_same<T, Array>::value)
      return value.type() == ArrayType;
   else if (boost::is_same<T, std::string>::value)
      return value.type() == StringType;
   else if (boost::is_same<T, bool>::value)
      return value.type() == TrueType || value.type() == FalseType;
   else if (boost::is_same<T, int>::value)
      return value.type() == NumberType && value.get_impl().IsInt();
   else if (boost::is_same<T, unsigned int>::value)
      return value.type() == NumberType && value.get_impl().IsUint();
   else if (boost::is_same<T, int64_t>::value)
      return value.type() == NumberType && value.get_impl().IsInt64();
   else if (boost::is_same<T, uint64_t>::value)
      return value.type() == NumberType && value.get_impl().IsUint64();
   else if (boost::is_same<T, unsigned long>::value)
      return value.type() == NumberType && value.get_impl().IsUint();
   else if (boost::is_same<T, double>::value)
      return value.type() == NumberType && value.get_impl().IsDouble();
   else
      return false;
}

inline std::string typeAsString(int type)
{
   if (type == ObjectType)
      return "<Object>";
   else if (type == ArrayType)
      return "<Array>";
   else if (type == StringType)
      return "<String>";
   else if (type == TrueType || type == FalseType)
      return "<Boolean>";
   else if (type == NumberType)
      return "<Number>";
   else
      return "<unknown>";
}

namespace detail {

template <typename T>
int asJsonType(const T& object,
               boost::true_type)
{
   return object.type();
}

template <typename T>
int asJsonType(const T& object,
               boost::false_type)
{
   if (boost::is_same<T, int>::value)
      return NumberType;
   else if (boost::is_same<T, double>::value)
      return NumberType;
   else if (boost::is_same<T, std::string>::value)
      return StringType;
   
   LOG_ERROR_MESSAGE("Unexpected type");
   return NullType;
}

template <>
int asJsonType(const bool& object,
               boost::false_type);

template <typename T>
struct is_json_type : public boost::is_same<T, Value>
{
};

} // namespace detail

template <typename T>
int asJsonType(const T& object)
{
   return detail::asJsonType(
            object,
            detail::is_json_type<T>());
}

inline std::string typeAsString(const Value& value)
{
   if (value.is_null())
      return "<null>";
   return typeAsString(value.type());
}

inline void logIncompatibleTypes(const Value& value,
                                 const int expectedType,
                                 const ErrorLocation& location)
{
   if (value.type() != expectedType)
   {
      log::logErrorMessage("Invalid JSON type: expected '" +
                           typeAsString(expectedType) + "', got '" +
                           typeAsString(value.type()) + "'",
                           location);
   }
}

namespace detail {

template <typename T>
inline Value toJsonValue(const T& val)
{
   return Value(val);
}

template <typename T>
inline Value toJsonValue(const boost::optional<T>& val)
{
   return val ? Value(*val) : Value();
}

} // namespace detail

template <typename T>
inline Value toJsonValue(const T& val)
{
   return detail::toJsonValue(val);
}

inline Value toJsonValue(const boost::optional<std::string>& val)
{
   return val ? Value(*val) : Value();
}

Value toJsonString(const std::string& val);

template<typename T>
Array toJsonArray(const std::vector<T>& vector)
{
   Array results;
   for (const T& val : vector)
   {
      results.push_back(val);
   }
   return results;
}

template<typename T>
Array toJsonArray(const std::set<T>& set)
{
   Array results;
   for (const T& val : set)
   {
      results.push_back(val);
   }
   return results;
}

Object toJsonObject(const std::vector<std::pair<std::string,std::string> >& options);

std::vector<std::pair<std::string,std::string> > optionsFromJson(const Object& optionsJson);


bool fillSetString(const Array& array, std::set<std::string>* pSet);
bool fillVectorString(const Array& array, std::vector<std::string>* pVector);
bool fillVectorInt(const Array& array, std::vector<int>* pVector);
bool fillMap(const Object& array, std::map< std::string, std::vector<std::string> >* pMap);

bool parse(const std::string& input, Value* pValue);

void write(const Value& value, std::ostream& os);
void writeFormatted(const Value& value, std::ostream& os);

std::string write(const Value& value);
std::string writeFormatted(const Value& value);

} // namespace rapid_json
} // namespace core
} // namespace rstudio

#endif // CORE_JSON_RAPID_JSON_HPP

