package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"io"
	"testing"
	"time"
)

func TestBattleEscapePackets(t *testing.T) {
	s, clients := visibilityServer(t)
	s.cfg.data.Skills = &resource.Skills{}
	s.cfg.messages = map[int32]string{352: "used %s"}
	s.itemRoll = func(lo, hi int) int { return lo }
	now := time.Unix(200, 0)
	p := s.links[0]
	v := s.observer(p)
	v.login.State.ItemLimit = 28
	v.login.State.HP = 100
	v.login.Status.Values = [7]int32{100, 50, 4: 200}
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Items = make([]*character.Item, 28)
		l.Items[8] = &character.Item{Fields: [79]int32{9: 1, 45: 16, 63: 1}, Text: [13]string{1: "ticket"}}
		return true
	}) {
		t.Fatal("inventory")
	}
	item := v.presence.Items[0]
	h, code := s.prepareEncounter(p, now)
	if code != 0 {
		t.Fatal(code)
	}
	b, _ := s.world.Battle(h)
	b.SkillFlags = 4
	if _, code = b.Insert(1, 0, game.BattleActor{Number: 17, Enemy: game.BattleView{Kind: 2, Level: 100, HP: 10, MaxHP: 10}}); code != 0 || !s.initializeBattle(h) {
		t.Fatal("setup")
	}
	route := router{handlers: map[string]handler{"battle_command": s.receiveBattleCommand}}
	for _, line := range []string{"Rg E \n", "Rg G \n", "Rg E \n"} {
		if status, _ := route.route(p.entry, p.owner, []byte(line), now); status != handled {
			t.Fatal(line)
		}
	}
	if err := s.executeBattleTurn(h, now); err != nil {
		t.Fatal(err)
	}
	if _, live := s.world.Item(item); live || v.login.Items[8] != nil || v.walk.battle || s.executeBattleTurn(h, now) == nil {
		t.Fatal("escape cleanup")
	}
	view := inventoryView{s.cfg, &v.login, 200}
	want := "LYIm A|400|1| \nLYIm A|401|1| \nLYIm A|401|1| \n" + textPacket("Zd", "used ticket") + view.slots(0, 8) + "LYIm M|ESC|e0|f1|END| \n"
	buf := make([]byte, len(want))
	if _, err := io.ReadFull(clients[0], buf); err != nil || string(buf) != want {
		t.Fatal(err, string(buf), want)
	}
}

func TestBattleCommandRouting(t *testing.T) {
	s, clients := visibilityServerWithBattles(t, 2)
	s.cfg.data.Skills = &resource.Skills{}
	s.cfg.messages = map[int32]string{680: "bye"}
	s.itemRoll = func(lo, hi int) int { return lo }
	p, q, r := s.links[0], s.links[1], s.links[2]
	now := time.Unix(100, 0)
	h, code := s.prepareEncounter(p, now)
	if code != 0 || s.joinBattle(h, q, 0) != 0 {
		t.Fatal("join")
	}
	b, _ := s.world.Battle(h)
	b.SkillFlags = 4
	if _, code = b.Insert(1, 0, game.BattleActor{Number: 17, Enemy: game.BattleView{Kind: 2, HP: 10, MaxHP: 10}}); code != 0 || !s.initializeBattle(h) {
		t.Fatal("setup")
	}
	watch, ok := s.watchBattle(r, h, now)
	if !ok {
		t.Fatal("watch")
	}
	route := router{handlers: map[string]handler{"battle_command": s.receiveBattleCommand}}
	send := func(p *link, line string) {
		t.Helper()
		if status, _ := route.route(p.entry, p.owner, []byte(line+" \n"), now); status != handled {
			t.Fatal(line, status)
		}
	}
	read := func(i int, want string) {
		t.Helper()
		s.sendSelection(s.links[i], []byte("end\n"))
		want += "end\n"
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[i], buf); err != nil || string(buf) != want {
			t.Fatal(i, err, string(buf), want)
		}
	}
	a := &b.Roster[0][0].Actor
	send(r, "Rg E")
	send(p, "Rg W|0|A")
	saved := p.recipient.Battle
	p.recipient.Battle = -1
	send(p, "Rg E")
	p.recipient.Battle = saved
	stale := *p.entry
	if status, _ := s.receiveBattleCommand(request{entry: &stale, fields: []string{"Rg", "G"}}); status != handled || a.Commands[0].Action != -1 {
		t.Fatal("stale")
	}
	send(p, "Rg H|A")
	send(p, "Rg G")
	send(p, "Rg E")
	if a.Commands[0].Action != 4 || a.Commands[1].Action != 1 || b.Roster[0][1].Actor.Commands[0].Action != -1 {
		t.Fatal(a.Commands)
	}
	for i := 0; i < 3; i++ {
		read(i, "LYIm A|400|1| \nLYIm A|401|1| \nLYIm A|401|1| \n")
	}
	send(p, "Rg U")
	read(0, "Zd bye \n")
	read(1, "LYIm A|400|1| \n")
	read(2, "LYIm A|400|1| \n")
	if b.AtPosition(0) != nil || s.observer(p).walk.battle {
		t.Fatal("withdraw")
	}
	send(p, "Rg G")
	send(q, "NgMy")
	read(1, "Zd bye \n")
	if _, ok = s.world.Battle(h); ok || s.observer(r).walk.battle || r.recipient.Battle != -1 {
		t.Fatal("release")
	}
	if _, ok = s.world.Battle(watch); ok {
		t.Fatal("watch leak")
	}
	h2, code := s.prepareEncounter(p, now)
	if code != 0 || h2 == h || s.releaseBattle(h) {
		t.Fatal("reuse")
	}
	v := s.observer(p)
	s.draining = true
	s.removePlayer(p.entry.ID, v)
	if _, ok = s.world.Battle(h2); ok || v.walk.battle {
		t.Fatal("disconnect leak")
	}
}
