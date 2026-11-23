#include "SuperToolCSV.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace SuperToolCSVInternal
{
	static FString ResolveCSVPath(const FString& InPath)
	{
		FString Path = InPath.TrimStartAndEnd();
		if (Path.IsEmpty())
		{
			return FString();
		}

		if (FPaths::IsRelative(Path))
		{
#if WITH_EDITOR
			const FString BaseDir = FPaths::ProjectDir();
#else
			const FString BaseDir = FPaths::LaunchDir();
#endif
			Path = FPaths::Combine(BaseDir, Path);
		}

		FPaths::NormalizeFilename(Path);
		return Path;
	}

	static FString EscapeCSVCell(const FString& Cell)
	{
		bool bNeedsQuotes = false;
		for (const TCHAR Ch : Cell)
		{
			if (Ch == TEXT(',') || Ch == TEXT('"') || Ch == TEXT('\r') || Ch == TEXT('\n'))
			{
				bNeedsQuotes = true;
				break;
			}
		}

		if (!bNeedsQuotes)
		{
			return Cell;
		}

		FString Escaped;
		Escaped.Reserve(Cell.Len() + 4);
		Escaped.AppendChar(TEXT('"'));
		for (const TCHAR Ch : Cell)
		{
			if (Ch == TEXT('"'))
			{
				Escaped.Append(TEXT("\"\""));
			}
			else
			{
				Escaped.AppendChar(Ch);
			}
		}
		Escaped.AppendChar(TEXT('"'));
		return Escaped;
	}

	static FString SerializeRow(const TArray<FString>& Columns)
	{
		FString Line;
		for (int32 i = 0; i < Columns.Num(); ++i)
		{
			if (i > 0)
			{
				Line.AppendChar(TEXT(','));
			}
			Line.Append(EscapeCSVCell(Columns[i]));
		}
		return Line;
	}
}

TArray<FSuperToolCSVRow> UCSVTool::ParseCSVString(const FString& CSVContent)
{
	TArray<FSuperToolCSVRow> Rows;
	if (CSVContent.IsEmpty())
	{
		return Rows;
	}

	int32 Pos = 0;
	const int32 Len = CSVContent.Len();

	// 跳过 UTF-8 BOM (U+FEFF)
	if (Len > 0 && CSVContent[0] == static_cast<TCHAR>(0xFEFF))
	{
		Pos = 1;
	}

	FSuperToolCSVRow CurrentRow;
	FString CurrentCell;
	bool bInQuotes = false;
	bool bRowHasData = false;

	while (Pos < Len)
	{
		const TCHAR Ch = CSVContent[Pos];

		if (bInQuotes)
		{
			if (Ch == TEXT('"'))
			{
				if (Pos + 1 < Len && CSVContent[Pos + 1] == TEXT('"'))
				{
					CurrentCell.AppendChar(TEXT('"'));
					Pos += 2;
				}
				else
				{
					bInQuotes = false;
					++Pos;
				}
			}
			else
			{
				CurrentCell.AppendChar(Ch);
				++Pos;
			}
			continue;
		}

		if (Ch == TEXT('"') && CurrentCell.IsEmpty())
		{
			bInQuotes = true;
			bRowHasData = true;
			++Pos;
		}
		else if (Ch == TEXT(','))
		{
			CurrentRow.Columns.Add(MoveTemp(CurrentCell));
			CurrentCell.Reset();
			bRowHasData = true;
			++Pos;
		}
		else if (Ch == TEXT('\r') || Ch == TEXT('\n'))
		{
			if (Ch == TEXT('\r') && Pos + 1 < Len && CSVContent[Pos + 1] == TEXT('\n'))
			{
				Pos += 2;
			}
			else
			{
				++Pos;
			}

			CurrentRow.Columns.Add(MoveTemp(CurrentCell));
			CurrentCell.Reset();
			Rows.Add(MoveTemp(CurrentRow));
			CurrentRow.Columns.Reset();
			bRowHasData = false;
		}
		else
		{
			CurrentCell.AppendChar(Ch);
			bRowHasData = true;
			++Pos;
		}
	}

	if (bRowHasData || !CurrentCell.IsEmpty() || CurrentRow.Columns.Num() > 0)
	{
		CurrentRow.Columns.Add(MoveTemp(CurrentCell));
		Rows.Add(MoveTemp(CurrentRow));
	}

	return Rows;
}

FString UCSVTool::BuildCSVString(const TArray<FSuperToolCSVRow>& Rows)
{
	FString Output;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		if (i > 0)
		{
			Output.Append(TEXT("\r\n"));
		}
		Output.Append(SuperToolCSVInternal::SerializeRow(Rows[i].Columns));
	}
	return Output;
}

TArray<FSuperToolCSVRow> UCSVTool::ReadCSVFile(const FString& FilePath, bool& bSuccess)
{
	bSuccess = false;
	const FString FullPath = SuperToolCSVInternal::ResolveCSVPath(FilePath);
	if (FullPath.IsEmpty() || !FPaths::FileExists(FullPath))
	{
		return TArray<FSuperToolCSVRow>();
	}

	FString Content;
	if (!FFileHelper::LoadFileToString(Content, *FullPath))
	{
		return TArray<FSuperToolCSVRow>();
	}

	bSuccess = true;
	return ParseCSVString(Content);
}

bool UCSVTool::WriteCSVFile(const FString& FilePath, const TArray<FSuperToolCSVRow>& Rows)
{
	const FString FullPath = SuperToolCSVInternal::ResolveCSVPath(FilePath);
	if (FullPath.IsEmpty())
	{
		return false;
	}

	const FString Directory = FPaths::GetPath(FullPath);
	if (!Directory.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*Directory, true);
	}

	const FString Content = BuildCSVString(Rows);
	return FFileHelper::SaveStringToFile(
		Content,
		*FullPath,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM
	);
}

bool UCSVTool::AppendCSVRow(const FString& FilePath, const TArray<FString>& Columns)
{
	const FString FullPath = SuperToolCSVInternal::ResolveCSVPath(FilePath);
	if (FullPath.IsEmpty())
	{
		return false;
	}

	const FString Directory = FPaths::GetPath(FullPath);
	if (!Directory.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*Directory, true);
	}

	const FString SerializedRow = SuperToolCSVInternal::SerializeRow(Columns);
	const bool bFileExists = FPaths::FileExists(FullPath);
	const int64 ExistingSize = bFileExists ? IFileManager::Get().FileSize(*FullPath) : 0;

	FString ToAppend;
	if (ExistingSize > 0)
	{
		ToAppend = TEXT("\r\n") + SerializedRow;
	}
	else
	{
		ToAppend = SerializedRow;
	}

	return FFileHelper::SaveStringToFile(
		ToAppend,
		*FullPath,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
		&IFileManager::Get(),
		FILEWRITE_Append
	);
}
