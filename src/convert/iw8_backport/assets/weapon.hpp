#pragma once

namespace zonetool::iw8::converter::backport::weapon
{
	void dump(WeaponCompleteDef* asset);
	void dump_net_const_strings(NetConstStrings* asset);
	void dump_pending();
}
