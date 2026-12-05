#include "auto_serial/internal/initializer_count.h"

#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace
{

using auto_serial::internal::CountInitializers;
using auto_serial::internal::kInitializerSlots;

struct Simple
{
	int hp;
	float angle;
	std::string name;
};

struct WithArray
{
	int values[3];
	std::optional<int> maybe;
	std::vector<int> list;
};

static_assert(CountInitializers<Simple>() == 3);
static_assert(CountInitializers<WithArray>() ==
              kInitializerSlots<int[3]> + 1 + 1);

TEST(InitializerCountTest, CountsAggregateMembers) { SUCCEED(); }

}  // namespace
