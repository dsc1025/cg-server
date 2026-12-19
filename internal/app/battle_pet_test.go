package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
	"time"
)

func TestBattlePetLeaves(t *testing.T) {
	s, _ := visibilityServer(t)
	s.itemRoll = func(lo, hi int) int { return lo }
	s.luckRoll = func() uint32 { return 1 }
	s.cfg.data.Skills = &resource.Skills{}
	p := s.links[0]
	v := s.observer(p)
	pet := &character.Pet{Fields: [73]int32{0: 3, 9: 20, 70: 2}}
	pet.Status.Values[0] = 20
	pet.Equipment[0] = &character.Item{Fields: [79]int32{65: 7}}
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: pet}
		l.State.Charm, l.State.DefaultPet, l.State.HP = 7, 0, 100
		return true
	}) {
		t.Fatal("assets")
	}
	id := v.presence.Pets[0]
	h, code := s.prepareEncounter(p, time.Unix(100, 0))
	if code != 0 {
		t.Fatal(code)
	}
	b, _ := s.world.Battle(h)
	if _, code := b.Insert(1, 0, game.BattleActor{Number: 25, Enemy: game.BattleView{Kind: 2, HP: 50}}); code != 0 || !s.initializeBattle(h) {
		t.Fatal("battle")
	}
	b.SideFlags = [2]uint32{}
	a := &b.Entry(id.Number()).Actor
	a.State = 3
	a.Commands[0] = resource.Command{Action: 1, Target: -1, Tech: -1}
	if err := b.ExecuteTurn(101, s.cfg.data, game.ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if _, live := s.world.Pet(id); live || b.Entry(id.Number()) != nil || len(v.login.Pets) != 0 || len(v.presence.Pets) != 0 || len(v.presence.Items) != 0 || v.login.State.DefaultPet != -1 || v.login.State.Charm != 2 || string(b.Transcript) != "M|PNO|a5|PLV|a5|" {
		t.Fatal(live, v.login.State.Charm, string(b.Transcript))
	}
}
