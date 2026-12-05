#include "auto_serial_gen/lock.h"

#include <gtest/gtest.h>

#include "test_util.h"

namespace auto_serial_gen
{
namespace
{

using testing::ErrorCodes;
using testing::ParseText;

RecordType Type(std::string_view members)
{
	auto parsed = ParseText("struct AUTO_SERIAL Save { " +
	                        std::string(members) + " };");
	EXPECT_FALSE(parsed.diagnostics.HasErrors());
	return parsed.types.at(0);
}

constexpr std::string_view kHeader =
    "# Member numbers of AUTO_SERIAL types, written by "
    "auto_serial_gen.\n"
    "# Commit this file. Numbers are never reused.\n";

TEST(LockTest, NumbersNewMembersInOrder)
{
	Lock lock;
	Diagnostics diagnostics;
	lock.Update(Type("int hp; float angle;"), false, "t.h", diagnostics);
	EXPECT_EQ(lock.Serialize(),
	          std::string(kHeader) + "Save hp 1\nSave angle 2\n");
}

TEST(LockTest, RetiresRemovedMembersAndNeverReusesNumbers)
{
	Lock lock;
	Diagnostics diagnostics;
	ASSERT_TRUE(lock.Load("Save hp 1\nSave angle 2\nSave shots 3\n", "lock",
	                      diagnostics));
	lock.Update(Type("int hp; int shots;"), false, "t.h", diagnostics);
	lock.Update(Type("int hp; int shots; int phase; float angle;"), false,
	            "t.h", diagnostics);
	EXPECT_FALSE(diagnostics.HasErrors());
	EXPECT_EQ(lock.Serialize(), std::string(kHeader) +
	                                "Save hp 1\nSave angle 2 retired\n"
	                                "Save shots 3\nSave phase 4\n"
	                                "Save angle 5\n");
	EXPECT_EQ(lock.IdOf("Save", "angle"), 5);
}

TEST(LockTest, StopsWhenMembersDisappearAndAppearTogether)
{
	Lock lock;
	Diagnostics diagnostics;
	ASSERT_TRUE(lock.Load("Save hp 1\nSave angle 2\n", "lock", diagnostics));
	lock.Update(Type("int hp; float rotation;"), false, "t.h", diagnostics);
	EXPECT_EQ(ErrorCodes(diagnostics), std::vector<std::string>{"AS0301"});
	EXPECT_EQ(lock.IdOf("Save", "angle"), 2);

	Diagnostics accepted;
	lock.Update(Type("int hp; float rotation;"), true, "t.h", accepted);
	EXPECT_FALSE(accepted.HasErrors());
	EXPECT_EQ(lock.IdOf("Save", "rotation"), 3);
	EXPECT_EQ(lock.IdOf("Save", "angle"), std::nullopt);
}

TEST(LockTest, RejectsMalformedLines)
{
	Lock lock;
	Diagnostics diagnostics;
	EXPECT_FALSE(lock.Load("# comment\nSave hp one\n", "lock", diagnostics));
	ASSERT_EQ(ErrorCodes(diagnostics), std::vector<std::string>{"AS0300"});
	EXPECT_EQ(diagnostics.list()[0].line, 2);
}

}  // namespace
}  // namespace auto_serial_gen
