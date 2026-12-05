#include "auto_serial_gen/options.h"

#include <gtest/gtest.h>

#include <sstream>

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
	EXPECT_FALSE(Options::Create({}, std::nullopt, std::nullopt, {}, false));
}

TEST(OptionsTest, LockDefaultsToCurrentFolder)
{
	const auto options =
	    Options::Create({"a.h"}, std::nullopt, std::nullopt, {}, false);
	ASSERT_TRUE(options);
	EXPECT_EQ(options->lock_path(), fs::path("auto_serial.lock"));
}

TEST(OptionsTest, OutputDirectoryIsNextToHeaderWhenOmitted)
{
	const auto options =
	    Options::Create({"a.h"}, std::nullopt, std::nullopt, {}, false);
	ASSERT_TRUE(options);
	std::error_code error;
	EXPECT_EQ(options->OutputDirectoryFor("sub/a.h", error),
	          fs::absolute("sub"));
	EXPECT_FALSE(error);
}

TEST(OptionsTest, OutputDirectoryIsTheGivenOne)
{
	const auto options =
	    Options::Create({"a.h"}, std::nullopt, fs::path("out"), {}, false);
	ASSERT_TRUE(options);
	std::error_code error;
	EXPECT_EQ(options->OutputDirectoryFor("sub/a.h", error),
	          fs::absolute("out"));
	EXPECT_FALSE(error);
}

TEST(ParseArgumentsTest, ReadsEveryOption)
{
	std::ostringstream err;
	const auto options =
	    Parse({"--lock", "x.lock", "--output-dir", "out", "--ignore-macro",
	           "API", "--accept-removal", "a.h", "b"},
	          err);
	EXPECT_EQ(options, Options::Create({"a.h", "b"}, fs::path("x.lock"),
	                                   fs::path("out"), {"API"}, true));
	EXPECT_EQ(err.str(), "");
}

TEST(ParseArgumentsTest, RejectsNoInputs)
{
	std::ostringstream err;
	EXPECT_FALSE(Parse({"--accept-removal"}, err));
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
