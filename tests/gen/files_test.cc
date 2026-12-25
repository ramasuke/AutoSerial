#include "auto_serial_gen/files.h"

#include <algorithm>
#include <fstream>
#include <random>
#include <string>

#include <gtest/gtest.h>

namespace auto_serial_gen
{
namespace
{

namespace fs = std::filesystem;

class CollectHeadersTest : public ::testing::Test
{
protected:
	void SetUp() override
	{
		// テストは 1 つずつ別のプロセスで並んで走るので、フォルダを分ける。
		const auto* info =
		    ::testing::UnitTest::GetInstance()->current_test_info();
		root_ = fs::temp_directory_path() /
		        ("auto_serial_gen_files_test_" + std::string(info->name()) +
		         "_" + std::to_string(std::random_device{}()));
		fs::remove_all(root_);
		fs::create_directories(root_);
	}

	void TearDown() override { fs::remove_all(root_); }

	void Touch(const fs::path& relative)
	{
		fs::create_directories((root_ / relative).parent_path());
		std::ofstream(root_ / relative) << "\n";
	}

	// root_ からの相対パスを、並べて返す。
	std::vector<std::string> Collect()
	{
		Diagnostics diagnostics;
		std::vector<std::string> names;
		for (const fs::path& file : CollectHeaders({root_}, diagnostics))
		{
			names.push_back(fs::relative(file, root_).generic_string());
		}
		std::ranges::sort(names);
		EXPECT_FALSE(diagnostics.HasErrors());
		return names;
	}

	fs::path root_;
};

TEST_F(CollectHeadersTest, ReadsHeadersInSubfolders)
{
	Touch("a.h");
	Touch("sub/b.hpp");
	Touch("sub/c.cc");
	Touch("sub/b.auto_serial.h");
	EXPECT_EQ(Collect(), (std::vector<std::string>{"a.h", "sub/b.hpp"}));
}

TEST_F(CollectHeadersTest, SkipsCMakeBuildFolders)
{
	Touch("a.h");
	Touch("build/CMakeCache.txt");
	Touch("build/_deps/other/include/other.h");
	Touch("out/release/CMakeCache.txt");
	Touch("out/release/generated.h");
	Touch("out/kept.h");
	EXPECT_EQ(Collect(), (std::vector<std::string>{"a.h", "out/kept.h"}));
}

TEST_F(CollectHeadersTest, SkipsFoldersStartingWithDot)
{
	Touch("a.h");
	Touch(".git/hooks/x.h");
	Touch(".vs/cache.h");
	EXPECT_EQ(Collect(), (std::vector<std::string>{"a.h"}));
}

// 渡されたフォルダそのものは、ビルドのフォルダでも読む。
TEST_F(CollectHeadersTest, ReadsTheGivenFolderItself)
{
	Touch("CMakeCache.txt");
	Touch("a.h");
	EXPECT_EQ(Collect(), (std::vector<std::string>{"a.h"}));
}

}  // namespace
}  // namespace auto_serial_gen
