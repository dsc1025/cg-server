package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
	"time"
)

func TestGroundExpiryBoundaries(t *testing.T) {
	s := walkServer(t)
	c := cell(s.links[0])
	s.cfg.setup.Numbers = map[string]int32{"golddeletetime": 10}
	s.cfg.runtime.Rules.ItemDeleteTime = 10 * time.Second
	gold, ok := s.world.DropGold(c, 1, 100)
	if !ok {
		t.Fatal("drop gold")
	}
	item := &character.Item{Text: [13]string{6: "IDTW"}}
	h, ok := s.world.PlaceBox(c, item, 100)
	if !ok {
		t.Fatal("place item")
	}
	s.watchGround(110)
	if !s.world.GroundActive(gold) || s.world.GroundActive(h) {
		t.Fatal("gold expires strictly after the limit, item at the limit")
	}
	s.watchGround(111)
	if s.world.GroundActive(gold) {
		t.Fatal("gold retained")
	}
	gold, ok = s.world.DropGold(c, 1, 1<<31-1)
	if !ok {
		t.Fatal("drop gold at signed boundary")
	}
	h, ok = s.world.PlaceBox(c, item, 100)
	if !ok {
		t.Fatal("replace item")
	}
	s.cfg.runtime.Rules.ItemDeleteTime = (1 << 31) * time.Second
	s.watchGround(101)
	if !s.world.GroundActive(h) {
		t.Fatal("unsigned item lifetime truncated")
	}
	s.watchGround(-1<<31 + 200)
	if !s.world.GroundActive(gold) || s.world.GroundActive(h) {
		t.Fatal("timestamp width")
	}
}
