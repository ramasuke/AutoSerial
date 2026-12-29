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
	auto parsed = ParseText("struct Save { AUTO_SERIAL_CLASS(Save) " +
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
	lock.Update(Type("int hp; float angle;"));
	EXPECT_EQ(lock.Serialize(),
	          std::string(kHeader) + "Save hp 1\nSave angle 2\n");
}

TEST(LockTest, RetiresRemovedMembersAndNeverReusesNumbers)
{
	Lock lock;
	Diagnostics diagnostics;
	ASSERT_TRUE(lock.Load("Save hp 1\nSave angle 2\nSave shots 3\n", "lock",
	                      diagnostics));
	lock.Update(Type("int hp; int shots;"));
	lock.Update(Type("int hp; int shots; int phase; float angle;"));
	EXPECT_EQ(lock.Serialize(), std::string(kHeader) +
	                                "Save hp 1\nSave angle 2 retired\n"
	                                "Save shots 3\nSave phase 4\n"
	                                "Save angle 5\n");
	EXPECT_EQ(lock.IdOf("Save", "angle"), 5);
}

TEST(LockTest, RenamedMemberGetsNewNumber)
{
	Lock lock;
	Diagnostics diagnostics;
	ASSERT_TRUE(lock.Load("Save hp 1\nSave angle 2\n", "lock", diagnostics));
	lock.Update(Type("int hp; float rotation;"));
	EXPECT_EQ(lock.IdOf("Save", "rotation"), 3);
	EXPECT_EQ(lock.IdOf("Save", "angle"), std::nullopt);
}

RecordType Derived(std::string_view bases)
{
	auto parsed = ParseText("struct Save : " + std::string(bases) +
	                        " { AUTO_SERIAL_CLASS(Save) int hp; };");
	EXPECT_FALSE(parsed.diagnostics.HasErrors());
	return parsed.types.at(0);
}

TEST(LockTest, NumbersBasesBeforeMembers)
{
	Lock lock;
	lock.Update(Derived("A, public B"));
	EXPECT_EQ(lock.Serialize(),
	          std::string(kHeader) + "Save :A 1\nSave :B 2\nSave hp 3\n");
	EXPECT_EQ(lock.IdOf("Save", Lock::BaseKey("B")), 2);
}

TEST(LockTest, AddedBaseGetsTheNextNumber)
{
	Lock lock;
	Diagnostics diagnostics;
	ASSERT_TRUE(lock.Load("Save hp 1\n", "lock", diagnostics));
	lock.Update(Derived("A"));
	EXPECT_EQ(lock.Serialize(),
	          std::string(kHeader) + "Save hp 1\nSave :A 2\n");
}

TEST(LockTest, ReorderedBasesKeepTheirNumbers)
{
	Lock lock;
	lock.Update(Derived("A, B"));
	const std::string before = lock.Serialize();
	lock.Update(Derived("B, A"));
	EXPECT_EQ(lock.Serialize(), before);
}

TEST(LockTest, RetiresRemovedAndReplacedBases)
{
	Lock lock;
	lock.Update(Derived("A, B"));
	lock.Update(Derived("B"));
	lock.Update(Derived("X"));
	EXPECT_EQ(lock.Serialize(), std::string(kHeader) +
	                                "Save :A 1 retired\nSave :B 2 retired\n"
	                                "Save hp 3\nSave :X 4\n");
}

TEST(LockTest, BaseWithSpacesSurvivesAReload)
{
	Lock lock;
	lock.Update(Derived("Base<int, 2>"));
	const std::string text = lock.Serialize();
	EXPECT_EQ(text,
	          std::string(kHeader) + "Save :Base<int,2> 1\nSave hp 2\n");

	Lock reloaded;
	Diagnostics diagnostics;
	ASSERT_TRUE(reloaded.Load(text, "lock", diagnostics));
	reloaded.Update(Derived("Base<int, 2>"));
	EXPECT_EQ(reloaded.Serialize(), text);
}

TEST(LockTest, NumbersTypesAcrossTheWholeLock)
{
	Lock lock;
	Diagnostics diagnostics;
	ASSERT_TRUE(lock.Load("Gone @ 7\nSave @ 2\nSave hp 1\n", "lock",
	                      diagnostics));
	lock.Update(Type("int hp;"));
	lock.NumberTypes({"B", "A", "Save"});
	EXPECT_EQ(lock.TypeIdOf("Save"), 2);
	EXPECT_EQ(lock.Serialize(), std::string(kHeader) +
	                                "A @ 8\nB @ 9\nGone @ 7\n"
	                                "Save @ 2\nSave hp 1\n");
}

// 別々のブランチで足した型が、マージで同じ番号になったとき。
TEST(LockTest, RejectsConflictingTypeNumbers)
{
	for (const std::string_view text : {"A @ 1\nB @ 1\n", "A @ 1\nA @ 2\n"})
	{
		Lock lock;
		Diagnostics diagnostics;
		EXPECT_FALSE(lock.Load(text, "lock", diagnostics));
		ASSERT_EQ(ErrorCodes(diagnostics), std::vector<std::string>{"AS0301"});
		EXPECT_EQ(diagnostics.list()[0].line, 2);
	}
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
