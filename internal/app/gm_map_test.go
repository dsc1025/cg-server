package app

import (
	"fmt"
	"testing"
)

func TestGMMapObject(t *testing.T) {
	s, _, send := gmFixture(t)
	done := textPacket("Zd", "GM command completed.")
	if got := send("[setobj 0 1 40 30 65535]"); got != done {
		t.Fatal(got)
	}
	for i, p := range s.links {
		if (p.peer.Pending() > 0) != (i <= 4) {
			t.Fatal("recipient", i)
		}
	}
	if send("[setobj 0 1 40 30 -1]") != done {
		t.Fatal("preserve")
	}
	for _, arg := range []string{"0 1 40 30 -2", "0 1 40 30 65536", "0 1 100 30 1", "0 1 -1 30 1", "6 1 40 30 1", "0 1 40 30"} {
		if got := send("[setobj " + arg + "]"); got != textPacket("Zd", "GM command failed: invalid map cell or object.") {
			t.Fatal(arg, got)
		}
	}
	if got := send("[battlemap]"); got != textPacket("Zd", "obj(65535) tile(0) 0 0 0") {
		t.Fatal(got)
	}
	if got := send("[battlemap x]"); got != textPacket("Zd", "GM command failed: unexpected arguments.") {
		t.Fatal(got)
	}
}

func TestGMMapEffects(t *testing.T) {
	s, v, send := gmFixture(t)
	other := s.observer(s.links[9])
	other.effectMask = 4
	done := textPacket("Zd", "GM command completed.")
	if send("[effect 1 3 1]") != done || send("[effect 1 1 0]") != done || v.effectMask != 2 || s.observer(s.links[8]).effectMask != 2 || other.effectMask != 4 || s.links[9].peer.Pending() != 0 {
		t.Fatal("floor")
	}
	if send("[effect alloff x]") != textPacket("Zd", "GM command failed: invalid effect arguments.") || v.effectMask != 2 {
		t.Fatal("bad arguments")
	}
	if send("[effect alloff]") != done || v.effectMask != 0 || other.effectMask != 0 || s.links[9].peer.Pending() == 0 {
		t.Fatal("clear")
	}
}

func TestGMMorph(t *testing.T) {
	s, v, send := gmFixture(t)
	for i := int32(0); i < 4; i++ {
		s.cfg.messages[1827+i] = fmt.Sprint(i)
	}
	for _, tc := range []struct {
		arg  string
		mode int32
	}{{"1", 1}, {"2x", 2}, {"-1", 3}, {"999", 3}, {"bad", 0}} {
		if got := send("[morph " + tc.arg + "]"); got != textPacket("Zd", fmt.Sprint(tc.mode)) || s.morphMode != tc.mode {
			t.Fatal(tc, got)
		}
	}
	a := &v.login.State
	if got := send("[metamo 100022]"); got != textPacket("Zd", "GM command completed.") || a.BaseImageNumber != 100022 || a.BaseBaseImageNumber != 100022 || a.OriginalImageNumber != 100022 || s.links[1].peer.Pending() == 0 {
		t.Fatal(got, a.BaseImageNumber)
	}
	if send("[metamo -1]") != textPacket("Zd", "GM command failed: invalid image number.") || a.OriginalImageNumber != 100022 {
		t.Fatal("invalid")
	}
	a.Penalty = 10
	if send("[metamo 77]") != textPacket("Zd", "GM command failed: image updated but recalculation failed.") || a.OriginalImageNumber != 77 {
		t.Fatal("recalculation")
	}
}
