#include "auto_serial_gen/options.h"

#include <fstream>
#include <sstream>

#include <gtest/gtest.h>

namespace auto_serial_gen
{
namespace
{

namespace fs = std::filesystem;

std::optional<Options> Parse(std::initializer_list<const char*> arguments,
                             std::ostream& err)
{
	std::vector<const char*> all = {"auto_serial_gen"};
	all.insert(all.end(), arguments);
	return ParseArguments(static_cast<int>(all.size()), all.data(), err);
}

TEST(OptionsTest, RejectsNoInputs)
{
	EXPECT_FALSE(Options::Create({}, std::nullopt, std::nullopt, {}));
}

TEST(OptionsTest, LockDefaultsToCurrentFolder)
{
	const auto options =
	    Options::Create({"a.h"}, std::nullopt, std::nullopt, {});
	ASSERT_TRUE(options);
	EXPECT_EQ(options->lock_path(), fs::path("auto_serial.lock"));
}

TEST(OptionsTest, OutputDirectoryIsNextToHeaderWhenOmitted)
{
	const auto options =
	    Options::Create({"a.h"}, std::nullopt, std::nullopt, {});
	ASSERT_TRUE(options);
	std::error_code error;
	EXPECT_EQ(options->OutputDirectoryFor("sub/a.h", error),
	          fs::absolute("sub"));
	EXPECT_FALSE(error);
}

TEST(OptionsTest, OutputDirectoryIsTheGivenOne)
{
	const auto options =
	    Options::Create({"a.h"}, std::nullopt, fs::path("out"), {});
	ASSERT_TRUE(options);
	std::error_code error;
	EXPECT_EQ(options->OutputDirectoryFor("sub/a.h", error),
	          fs::absolute("out"));
	EXPECT_FALSE(error);
}

TEST(ParseArgumentsTest, ReadsEveryOption)
{
	std::ostringstream err;
	const auto options = Parse({"--lock", "x.lock", "--output-dir", "out",
	                            "--ignore-macro", "API", "a.h", "b"},
	                           err);
	EXPECT_EQ(options, Options::Create({"a.h", "b"}, fs::path("x.lock"),
	                                   fs::path("out"), {"API"}));
	EXPECT_EQ(err.str(), "");
}

TEST(ParseArgumentsTest, ReadsArgumentsFromResponseFile)
{
	const fs::path file = fs::temp_directory_path() / "auto_serial_gen.rsp";
	{
		std::ofstream out(file, std::ios::binary);
		out << "\xEF\xBB\xBF--lock\r\nx y.lock\r\n\r\n\xE5\xBC\xBE/a.h\n";
	}
	std::ostringstream err;
	const std::string argument = "@" + file.string();
	const auto options = Parse({argument.c_str()}, err);
	fs::remove(file);
	EXPECT_EQ(options, Options::Create({fs::path(u8"\u5F3E/a.h")},
	                                   fs::path("x y.lock"), std::nullopt, {}));
	EXPECT_EQ(err.str(), "");
}

TEST(ParseArgumentsTest, RejectsMissingResponseFile)
{
	std::ostringstream err;
	EXPECT_FALSE(Parse({"@no/such/file.rsp"}, err));
	EXPECT_NE(err.str().find("cannot read"), std::string::npos);
}

TEST(ParseArgumentsTest, RejectsNoInputs)
{
	std::ostringstream err;
	EXPECT_FALSE(Parse({"--lock", "x.lock"}, err));
	EXPECT_NE(err.str(), "");
}

TEST(ParseArgumentsTest, RejectsUnknownOption)
{
	std::ostringstream err;
	EXPECT_FALSE(Parse({"--unknown", "a.h"}, err));
	EXPECT_NE(err.str().find("unknown option '--unknown'"), std::string::npos);
}

}  // namespace
}  // namespace auto_serial_gen
