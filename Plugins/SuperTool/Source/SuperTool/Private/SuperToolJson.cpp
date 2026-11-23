#include "SuperToolJson.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Policies/PrettyJsonPrintPolicy.h"

namespace SuperToolJsonInternal
{
	struct FPathToken
	{
		bool bIsIndex = false;
		FString FieldName;
		int32 ArrayIndex = INDEX_NONE;
	};

	static bool ParsePathTokens(const FString& FieldPath, TArray<FPathToken>& OutTokens)
	{
		OutTokens.Reset();
		const FString Trimmed = FieldPath.TrimStartAndEnd();
		if (Trimmed.IsEmpty())
		{
			return true;
		}

		const int32 Len = Trimmed.Len();
		int32 Pos = 0;

		while (Pos < Len)
		{
			if (Trimmed[Pos] == TEXT('.'))
			{
				if (Pos == 0 || Pos == Len - 1 || Trimmed[Pos + 1] == TEXT('.'))
				{
					return false;
				}
				++Pos;
				continue;
			}

			if (Trimmed[Pos] == TEXT('['))
			{
				const int32 ClosePos = Trimmed.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Pos + 1);
				if (ClosePos == INDEX_NONE || ClosePos == Pos + 1)
				{
					return false;
				}

				const FString IndexStr = Trimmed.Mid(Pos + 1, ClosePos - Pos - 1).TrimStartAndEnd();
				if (IndexStr.IsEmpty() || !IndexStr.IsNumeric())
				{
					return false;
				}

				const int32 IndexVal = FCString::Atoi(*IndexStr);
				if (IndexVal < 0)
				{
					return false;
				}

				FPathToken Token;
				Token.bIsIndex = true;
				Token.ArrayIndex = IndexVal;
				OutTokens.Add(Token);

				Pos = ClosePos + 1;
				continue;
			}

			const int32 Start = Pos;
			while (Pos < Len && Trimmed[Pos] != TEXT('.') && Trimmed[Pos] != TEXT('['))
			{
				if (Trimmed[Pos] == TEXT(']'))
				{
					return false;
				}
				++Pos;
			}

			FString Key = Trimmed.Mid(Start, Pos - Start);
			if (Key.IsEmpty())
			{
				return false;
			}

			FPathToken Token;
			Token.bIsIndex = false;
			Token.FieldName = MoveTemp(Key);
			OutTokens.Add(Token);
		}

		return OutTokens.Num() > 0;
	}

	static bool DeserializeAny(const FString& JsonString, TSharedPtr<FJsonValue>& OutRoot)
	{
		const FString Trimmed = JsonString.TrimStartAndEnd();
		if (Trimmed.IsEmpty())
		{
			return false;
		}

		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Trimmed);
		return FJsonSerializer::Deserialize(Reader, OutRoot) && OutRoot.IsValid();
	}

	static bool DeserializeObject(const FString& JsonString, TSharedPtr<FJsonObject>& OutObject)
	{
		const FString Trimmed = JsonString.TrimStartAndEnd();
		if (Trimmed.IsEmpty())
		{
			OutObject = MakeShared<FJsonObject>();
			return true;
		}

		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Trimmed);
		return FJsonSerializer::Deserialize(Reader, OutObject) && OutObject.IsValid();
	}

	static bool SerializeObject(const TSharedRef<FJsonObject>& JsonObject, bool bPrettyPrint, FString& OutString)
	{
		if (bPrettyPrint)
		{
			const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer =
				TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&OutString);
			return FJsonSerializer::Serialize(JsonObject, Writer);
		}
		else
		{
			const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
				TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&OutString);
			return FJsonSerializer::Serialize(JsonObject, Writer);
		}
	}

	static bool SerializeArray(const TArray<TSharedPtr<FJsonValue>>& JsonArray, bool bPrettyPrint, FString& OutString)
	{
		if (bPrettyPrint)
		{
			const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer =
				TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&OutString);
			return FJsonSerializer::Serialize(JsonArray, Writer);
		}
		else
		{
			const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
				TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&OutString);
			return FJsonSerializer::Serialize(JsonArray, Writer);
		}
	}

	static TSharedPtr<FJsonValue> ResolvePath(const TSharedPtr<FJsonValue>& Root, const FString& FieldPath)
	{
		if (!Root.IsValid())
		{
			return nullptr;
		}

		TArray<FPathToken> Tokens;
		if (!ParsePathTokens(FieldPath, Tokens))
		{
			return nullptr;
		}

		TSharedPtr<FJsonValue> Current = Root;
		for (const FPathToken& Token : Tokens)
		{
			if (!Current.IsValid())
			{
				return nullptr;
			}

			if (Token.bIsIndex)
			{
				if (Current->Type != EJson::Array)
				{
					return nullptr;
				}
				const TArray<TSharedPtr<FJsonValue>>& Arr = Current->AsArray();
				if (!Arr.IsValidIndex(Token.ArrayIndex))
				{
					return nullptr;
				}
				Current = Arr[Token.ArrayIndex];
			}
			else
			{
				if (Current->Type != EJson::Object)
				{
					return nullptr;
				}
				const TSharedPtr<FJsonObject> Obj = Current->AsObject();
				if (!Obj.IsValid())
				{
					return nullptr;
				}
				Current = Obj->TryGetField(Token.FieldName);
			}
		}

		return Current;
	}

	static FString JsonValueToString(const TSharedPtr<FJsonValue>& Value)
	{
		if (!Value.IsValid())
		{
			return FString();
		}

		switch (Value->Type)
		{
		case EJson::String:
			return Value->AsString();

		case EJson::Number:
		{
			const double Num = Value->AsNumber();
			const int64 AsInt = static_cast<int64>(Num);
			if (FMath::IsNearlyEqual(Num, static_cast<double>(AsInt), 1e-9))
			{
				return FString::Printf(TEXT("%lld"), AsInt);
			}
			return FString::SanitizeFloat(Num);
		}

		case EJson::Boolean:
			return Value->AsBool() ? TEXT("true") : TEXT("false");

		case EJson::Object:
		{
			FString Out;
			if (const TSharedPtr<FJsonObject> Obj = Value->AsObject())
			{
				SerializeObject(Obj.ToSharedRef(), false, Out);
			}
			return Out;
		}

		case EJson::Array:
		{
			FString Out;
			SerializeArray(Value->AsArray(), false, Out);
			return Out;
		}

		case EJson::Null:
		default:
			return FString();
		}
	}

	static FString SetFieldValue(const FString& JsonString, const FString& FieldPath, const TSharedPtr<FJsonValue>& NewValue, bool& bSuccess)
	{
		bSuccess = false;

		TArray<FPathToken> Tokens;
		if (!ParsePathTokens(FieldPath, Tokens) || Tokens.Num() == 0)
		{
			return JsonString;
		}

		// 写路径仅支持对象字段路径（不含数组下标）
		for (const FPathToken& Token : Tokens)
		{
			if (Token.bIsIndex)
			{
				return JsonString;
			}
		}

		TSharedPtr<FJsonObject> RootObj;
		if (!DeserializeObject(JsonString, RootObj))
		{
			return JsonString;
		}

		TSharedPtr<FJsonObject> CurrentObj = RootObj;
		for (int32 i = 0; i < Tokens.Num() - 1; ++i)
		{
			const FString& Segment = Tokens[i].FieldName;
			TSharedPtr<FJsonObject> NextObj;
			const TSharedPtr<FJsonValue> Existing = CurrentObj->TryGetField(Segment);

			if (Existing.IsValid() && Existing->Type == EJson::Object)
			{
				NextObj = Existing->AsObject();
			}
			else
			{
				NextObj = MakeShared<FJsonObject>();
				CurrentObj->SetObjectField(Segment, NextObj);
			}

			CurrentObj = NextObj;
		}

		CurrentObj->SetField(Tokens.Last().FieldName, NewValue);

		FString Output;
		if (SerializeObject(RootObj.ToSharedRef(), false, Output))
		{
			bSuccess = true;
			return Output;
		}

		return JsonString;
	}
}

bool UJsonTool::IsValidJson(const FString& JsonString)
{
	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return false;
	}
	return Root->Type == EJson::Object || Root->Type == EJson::Array;
}

FString UJsonTool::FormatJson(const FString& JsonString, bool bPrettyPrint, bool& bSuccess)
{
	bSuccess = false;
	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return JsonString;
	}

	FString Output;
	if (Root->Type == EJson::Object)
	{
		bSuccess = SuperToolJsonInternal::SerializeObject(Root->AsObject().ToSharedRef(), bPrettyPrint, Output);
	}
	else if (Root->Type == EJson::Array)
	{
		bSuccess = SuperToolJsonInternal::SerializeArray(Root->AsArray(), bPrettyPrint, Output);
	}

	return bSuccess ? Output : JsonString;
}

bool UJsonTool::HasJsonField(const FString& JsonString, const FString& FieldPath)
{
	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return false;
	}

	return SuperToolJsonInternal::ResolvePath(Root, FieldPath).IsValid();
}

FString UJsonTool::GetJsonString(const FString& JsonString, const FString& FieldPath, const FString& DefaultValue, bool& bFound)
{
	bFound = false;
	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return DefaultValue;
	}

	const TSharedPtr<FJsonValue> Target = SuperToolJsonInternal::ResolvePath(Root, FieldPath);
	if (!Target.IsValid() || Target->IsNull())
	{
		return DefaultValue;
	}

	bFound = true;
	return SuperToolJsonInternal::JsonValueToString(Target);
}

int32 UJsonTool::GetJsonInt(const FString& JsonString, const FString& FieldPath, int32 DefaultValue, bool& bFound)
{
	bFound = false;
	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return DefaultValue;
	}

	const TSharedPtr<FJsonValue> Target = SuperToolJsonInternal::ResolvePath(Root, FieldPath);
	if (!Target.IsValid())
	{
		return DefaultValue;
	}

	int32 OutVal = DefaultValue;
	if (Target->TryGetNumber(OutVal))
	{
		bFound = true;
		return OutVal;
	}

	if (Target->Type == EJson::String)
	{
		const FString Str = Target->AsString().TrimStartAndEnd();
		if (LexTryParseString(OutVal, *Str))
		{
			bFound = true;
			return OutVal;
		}
	}

	return DefaultValue;
}

float UJsonTool::GetJsonFloat(const FString& JsonString, const FString& FieldPath, float DefaultValue, bool& bFound)
{
	bFound = false;
	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return DefaultValue;
	}

	const TSharedPtr<FJsonValue> Target = SuperToolJsonInternal::ResolvePath(Root, FieldPath);
	if (!Target.IsValid())
	{
		return DefaultValue;
	}

	double OutVal = DefaultValue;
	if (Target->TryGetNumber(OutVal))
	{
		bFound = true;
		return static_cast<float>(OutVal);
	}

	if (Target->Type == EJson::String)
	{
		const FString Str = Target->AsString().TrimStartAndEnd();
		float Parsed = DefaultValue;
		if (LexTryParseString(Parsed, *Str))
		{
			bFound = true;
			return Parsed;
		}
	}

	return DefaultValue;
}

bool UJsonTool::GetJsonBool(const FString& JsonString, const FString& FieldPath, bool DefaultValue, bool& bFound)
{
	bFound = false;
	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return DefaultValue;
	}

	const TSharedPtr<FJsonValue> Target = SuperToolJsonInternal::ResolvePath(Root, FieldPath);
	if (!Target.IsValid())
	{
		return DefaultValue;
	}

	bool OutVal = DefaultValue;
	if (Target->TryGetBool(OutVal))
	{
		bFound = true;
		return OutVal;
	}

	return DefaultValue;
}

TArray<FString> UJsonTool::GetJsonArray(const FString& JsonString, const FString& FieldPath, bool& bFound)
{
	bFound = false;
	TArray<FString> Result;

	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return Result;
	}

	const TSharedPtr<FJsonValue> Target = SuperToolJsonInternal::ResolvePath(Root, FieldPath);
	if (!Target.IsValid() || Target->Type != EJson::Array)
	{
		return Result;
	}

	const TArray<TSharedPtr<FJsonValue>>& Items = Target->AsArray();
	Result.Reserve(Items.Num());
	for (const TSharedPtr<FJsonValue>& Item : Items)
	{
		Result.Add(SuperToolJsonInternal::JsonValueToString(Item));
	}

	bFound = true;
	return Result;
}

FString UJsonTool::SetJsonString(const FString& JsonString, const FString& FieldPath, const FString& Value, bool& bSuccess)
{
	return SuperToolJsonInternal::SetFieldValue(JsonString, FieldPath, MakeShared<FJsonValueString>(Value), bSuccess);
}

FString UJsonTool::SetJsonInt(const FString& JsonString, const FString& FieldPath, int32 Value, bool& bSuccess)
{
	return SuperToolJsonInternal::SetFieldValue(JsonString, FieldPath, MakeShared<FJsonValueNumber>(static_cast<double>(Value)), bSuccess);
}

FString UJsonTool::SetJsonFloat(const FString& JsonString, const FString& FieldPath, float Value, bool& bSuccess)
{
	return SuperToolJsonInternal::SetFieldValue(JsonString, FieldPath, MakeShared<FJsonValueNumber>(static_cast<double>(Value)), bSuccess);
}

FString UJsonTool::SetJsonBool(const FString& JsonString, const FString& FieldPath, bool Value, bool& bSuccess)
{
	return SuperToolJsonInternal::SetFieldValue(JsonString, FieldPath, MakeShared<FJsonValueBoolean>(Value), bSuccess);
}

FString UJsonTool::RemoveJsonField(const FString& JsonString, const FString& FieldPath, bool& bSuccess)
{
	bSuccess = false;

	TArray<SuperToolJsonInternal::FPathToken> Tokens;
	if (!SuperToolJsonInternal::ParsePathTokens(FieldPath, Tokens) || Tokens.Num() == 0)
	{
		return JsonString;
	}

	for (const SuperToolJsonInternal::FPathToken& Token : Tokens)
	{
		if (Token.bIsIndex)
		{
			return JsonString;
		}
	}

	TSharedPtr<FJsonObject> RootObj;
	if (JsonString.TrimStartAndEnd().IsEmpty() || !SuperToolJsonInternal::DeserializeObject(JsonString, RootObj))
	{
		return JsonString;
	}

	TSharedPtr<FJsonObject> CurrentObj = RootObj;
	for (int32 i = 0; i < Tokens.Num() - 1; ++i)
	{
		const TSharedPtr<FJsonValue> Existing = CurrentObj->TryGetField(Tokens[i].FieldName);
		if (!Existing.IsValid() || Existing->Type != EJson::Object)
		{
			return JsonString;
		}
		CurrentObj = Existing->AsObject();
	}

	const FString& TargetKey = Tokens.Last().FieldName;
	if (!CurrentObj->HasField(TargetKey))
	{
		return JsonString;
	}

	CurrentObj->RemoveField(TargetKey);

	FString Output;
	if (SuperToolJsonInternal::SerializeObject(RootObj.ToSharedRef(), false, Output))
	{
		bSuccess = true;
		return Output;
	}

	return JsonString;
}

FString UJsonTool::MakeJsonFromMap(const TMap<FString, FString>& KeyValues, bool bPrettyPrint)
{
	const TSharedRef<FJsonObject> RootObj = MakeShared<FJsonObject>();
	for (const TPair<FString, FString>& Pair : KeyValues)
	{
		RootObj->SetStringField(Pair.Key, Pair.Value);
	}

	FString Output;
	SuperToolJsonInternal::SerializeObject(RootObj, bPrettyPrint, Output);
	return Output;
}

TArray<FString> UJsonTool::GetJsonObjectKeys(const FString& JsonString, const FString& FieldPath, bool& bFound)
{
	bFound = false;
	TArray<FString> Keys;

	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return Keys;
	}

	const TSharedPtr<FJsonValue> Target = SuperToolJsonInternal::ResolvePath(Root, FieldPath);
	if (!Target.IsValid() || Target->Type != EJson::Object)
	{
		return Keys;
	}

	const TSharedPtr<FJsonObject> Obj = Target->AsObject();
	if (!Obj.IsValid())
	{
		return Keys;
	}

	Keys.Reserve(Obj->Values.Num());
	for (const auto& Pair : Obj->Values)
	{
		Keys.Add(FString(FStringView(Pair.Key)));
	}
	bFound = true;
	return Keys;
}

int32 UJsonTool::GetJsonArrayLength(const FString& JsonString, const FString& FieldPath, bool& bFound)
{
	bFound = false;

	TSharedPtr<FJsonValue> Root;
	if (!SuperToolJsonInternal::DeserializeAny(JsonString, Root))
	{
		return 0;
	}

	const TSharedPtr<FJsonValue> Target = SuperToolJsonInternal::ResolvePath(Root, FieldPath);
	if (!Target.IsValid() || Target->Type != EJson::Array)
	{
		return 0;
	}

	bFound = true;
	return Target->AsArray().Num();
}

FString UJsonTool::AppendJsonArrayString(const FString& JsonString, const FString& FieldPath, const FString& Value, bool& bSuccess)
{
	bSuccess = false;

	TArray<SuperToolJsonInternal::FPathToken> Tokens;
	if (!SuperToolJsonInternal::ParsePathTokens(FieldPath, Tokens) || Tokens.Num() == 0)
	{
		return JsonString;
	}

	for (const SuperToolJsonInternal::FPathToken& Token : Tokens)
	{
		if (Token.bIsIndex)
		{
			return JsonString;
		}
	}

	TSharedPtr<FJsonObject> RootObj;
	if (!SuperToolJsonInternal::DeserializeObject(JsonString, RootObj))
	{
		return JsonString;
	}

	TSharedPtr<FJsonObject> CurrentObj = RootObj;
	for (int32 i = 0; i < Tokens.Num() - 1; ++i)
	{
		const FString& Segment = Tokens[i].FieldName;
		TSharedPtr<FJsonObject> NextObj;
		const TSharedPtr<FJsonValue> Existing = CurrentObj->TryGetField(Segment);

		if (Existing.IsValid() && Existing->Type == EJson::Object)
		{
			NextObj = Existing->AsObject();
		}
		else
		{
			NextObj = MakeShared<FJsonObject>();
			CurrentObj->SetObjectField(Segment, NextObj);
		}

		CurrentObj = NextObj;
	}

	const FString& TargetKey = Tokens.Last().FieldName;
	TArray<TSharedPtr<FJsonValue>> Arr;
	const TSharedPtr<FJsonValue> ExistingTarget = CurrentObj->TryGetField(TargetKey);
	if (ExistingTarget.IsValid() && ExistingTarget->Type == EJson::Array)
	{
		Arr = ExistingTarget->AsArray();
	}

	Arr.Add(MakeShared<FJsonValueString>(Value));
	CurrentObj->SetArrayField(TargetKey, Arr);

	FString Output;
	if (SuperToolJsonInternal::SerializeObject(RootObj.ToSharedRef(), false, Output))
	{
		bSuccess = true;
		return Output;
	}

	return JsonString;
}
