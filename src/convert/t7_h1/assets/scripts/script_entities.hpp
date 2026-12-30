#pragma once

#include "../../include.hpp"

namespace zonetool::t7::converter::h1::scripts::script_entities
{
	void apply(map_source& source); // puts what the BO3 scripts do with entities into the entity string
	void clear();
}
