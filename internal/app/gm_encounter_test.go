package app

import (
	"strings"
	"testing"
)

func TestGMEncounter(t *testing.T) {
	s, v, send := gmFixture(t)
	setupBattleWaves(s)
	if send("[analyze]") != textPacket("Zd", "GM command failed: not in battle.") {
		t.Fatal("outside")
	}
	v.trial = 8
	v.walk.commands = "a"
	before := v.login.State.OtherFlags
	if send("[noencount x]") != textPacket("Zd", "GM command failed: unexpected arguments.") || v.login.State.OtherFlags != before {
		t.Fatal("arguments")
	}
	if send("[noencount]") != textPacket("Zd", "Random encounters disabled.") || send("[battlein]") != Numbers("dAgg", 0, 0)+textPacket("Zd", "GM command failed: encounters disabled.") || v.walk.battle || v.walk.commands != "a" {
		t.Fatal("disabled")
	}
	if send("[noencount]") != textPacket("Zd", "Random encounters enabled.") || v.login.State.OtherFlags != before {
		t.Fatal("restore")
	}
	if got := send("[battlein]"); got != textPacket("Zd", "GM command completed.") || !v.walk.battle || v.walk.commands != "" {
		t.Fatal(got, v.walk.battle)
	}
	if got := send("[analyze 10]"); strings.Count(got, "Zd ") != 10 || !strings.Contains(got, "PetFlg") {
		t.Fatal(got)
	}
	if send("[analyze 20]") != textPacket("Zd", "GM command failed: invalid battle position.") || send("[analyze 9]") != textPacket("Zd", "GM command failed: empty battle position.") {
		t.Fatal("position")
	}
}
