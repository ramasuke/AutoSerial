#include "auto_serial/expected.h"

#include <memory>
#include <string>
#include <utility>

#include <gtest/gtest.h>

namespace
{

using auto_serial::Error;
using auto_serial::ErrorCode;
using auto_serial::Expected;
using auto_serial::Unexpected;

Expected<int> Parse(bool ok)
{
	if (!ok)
	{
		return Unexpected(Error{ErrorCode::kBadValue, "x", {}});
	}
	return 7;
}

TEST(ExpectedTest, HoldsValueOrError)
{
	const auto good = Parse(true);
	ASSERT_TRUE(good.has_value());
	EXPECT_EQ(*good, 7);
	EXPECT_EQ(good.value_or(0), 7);

	const auto bad = Parse(false);
	ASSERT_FALSE(bad);
	EXPECT_EQ(bad.error().code, ErrorCode::kBadValue);
	EXPECT_EQ(bad.error().path, "x");
	EXPECT_EQ(bad.value_or(0), 0);
}

TEST(ExpectedTest, ChainsWithAndThenAndTransform)
{
	const auto doubled =
	    Parse(true).and_then([](int v) -> Expected<int> { return v * 2; });
	EXPECT_EQ(*doubled, 14);

	const auto text =
	    Parse(true).transform([](int v) { return std::to_string(v); });
	EXPECT_EQ(*text, "7");

	const auto failed = Parse(false).transform([](int v) { return v + 1; });
	EXPECT_EQ(failed.error().code, ErrorCode::kBadValue);
}

TEST(ExpectedTest, VoidHoldsOnlyError)
{
	Expected<void> ok;
	EXPECT_TRUE(ok.has_value());
	Expected<void> bad = Unexpected(Error{ErrorCode::kSyntax, {}, {}});
	ASSERT_FALSE(bad.has_value());
	EXPECT_EQ(bad.error().code, ErrorCode::kSyntax);
}

TEST(ExpectedTest, MovesOnlyTypes)
{
	Expected<std::unique_ptr<int>> owner = std::make_unique<int>(3);
	ASSERT_TRUE(owner.has_value());
	std::unique_ptr<int> taken = std::move(owner).value();
	EXPECT_EQ(*taken, 3);
}

TEST(ExpectedTest, UsesStdExpectedOnlyWhenAvailable)
{
#if AUTO_SERIAL_STD_EXPECTED
	static_assert(std::is_same_v<Expected<int>, std::expected<int, Error>>);
#endif
	SUCCEED();
}

}  // namespace
