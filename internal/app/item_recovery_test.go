package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
	"testing"
	"time"
)

func TestGroundPetRecovery(t *testing.T) {
	s, v, use := cardFixture(t, "IuRc")
	p := s.links[0]
	s.cfg.messages[1027], s.cfg.messages[1047] = "%s+%d", "cooldown"
	l := &v.login
	item := l.Items[8]
	item.Text[3], item.Fields[45], item.Fields[46] = "LP", 5, 10
	pet := &character.Pet{Fields: [73]int32{0: 3, 8: 1, 9: 5}}
	pet.Text[0], pet.Text[1], pet.Status.Values[0] = "pet", "nickname", 20
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: pet}
		return true
	}) {
		t.Fatal("pet")
	}
	accept := func() bool { return true }
	h, ok := s.world.DropAsset(v.presence, l, frontCell(p, v), 0, true, 90, 0, accept)
	if !ok {
		t.Fatal("drop")
	}
	selectPet := func() {
		t.Helper()
		if status, list := use(100); status != handled || list != textPacket("LY", "pet|1|") {
			t.Fatal(status, list)
		}
		status, reply := s.receiveItemTargets(request{entry: p.entry, fields: []string{"mjCv", protocol.Number(1)}})
		if status != handled || string(reply) != textPacket("nFV", "pet|1|0|5|20|0|0|") {
			t.Fatal(status, string(reply))
		}
	}
	confirm := func(now int64, index int32) string {
		t.Helper()
		status, out := s.receiveItem(request{entry: p.entry, now: time.Unix(now, 0),
			fields: []string{"iVfo", protocol.Number(40), protocol.Number(30), protocol.Number(8), protocol.Number(index)}})
		if status != handled {
			t.Fatal(status)
		}
		return string(out)
	}
	selectPet()
	l.State.Dir = 4
	if confirm(100, 0) != "" || pet.Fields[9] != 5 || item.Fields[9] != 2 {
		t.Fatal("out of reach")
	}
	l.State.Dir = 0
	selectPet()
	if out := confirm(100, 0); !strings.Contains(out, "nickname+1") || pet.Fields[9] != 6 || item.Fields[9] != 1 {
		t.Fatal(out, pet.Fields[9], item.Fields[9])
	}
	if _, list := use(110); list != textPacket("LY", "pet|1|") {
		t.Fatal(list)
	}
	if confirm(110, 1) != textPacket("Zd", "cooldown") {
		t.Fatal("cooldown boundary")
	}
	if eat, ok := s.world.PickAsset(v.presence, l, h, 0, accept); !ok || eat != 110 {
		t.Fatal("pickup", eat)
	}
	if confirm(111, 1) != "" || item.Fields[9] != 1 || pet.Fields[9] != 6 {
		t.Fatal("stale ground target")
	}
}

func TestRecoveryInjuryNotice(t *testing.T) {
	v := &player{presence: &game.Presence{}}
	v.login.State.DefaultPet = 2
	pet := &character.Pet{}
	pet.Fields[38] = 25
	v.login.Pets = map[int]*character.Pet{2: pet}
	if v.injuryNotice() != v.parameterPacket(45, 0) {
		t.Fatal("inactive mount")
	}
	v.walk.riding = true
	if v.injuryNotice() != v.parameterPacket(45, 1) {
		t.Fatal("injured mount")
	}
	pet.Fields[38] = 0
	v.login.State.Injury = 1
	if v.injuryNotice() != v.parameterPacket(45, 1) {
		t.Fatal("injured rider")
	}
	v.login.State.Injury = 0
	if v.injuryNotice() != v.parameterPacket(45, 0) {
		t.Fatal("both recovered")
	}
}
