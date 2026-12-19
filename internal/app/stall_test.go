package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
	"testing"
	"time"
)

func stallFixture(t *testing.T) (*server, *player, func(int, int32), func(int, int64, string) string, string, string) {
	t.Helper()
	s, a, _ := cardFixture(t, "")
	s.cfg.primary = map[string]string{"stallmaps": "1,2", "stallmax": "2"}
	for _, i := range []int{1, 2} {
		b := s.observer(s.links[i])
		b.login.State.Gold, b.login.State.ItemLimit, b.login.State.Level = 100, 28, 10
		b.login.Items = make([]*character.Item, 28)
		b.login.Pets = map[int]*character.Pet{}
	}
	for id, msg := range map[int32]string{1884: "limit %d", 1885: "full %d", 1886: "level %s", 1887: "failed %s", 1888: "bought %s %d", 1889: "sold %s %d"} {
		s.cfg.messages[id] = msg
	}
	a.login.Items[8].Text[1] = "card"
	if !s.world.EditAssets(a.presence, &a.login, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: {Fields: [73]int32{0: 3, 8: 1, 42: 3}, Text: [5]string{"bird", "", a.login.State.CDKey}}}
		return true
	}) {
		t.Fatal("pet")
	}
	move := func(slot int, x int32) {
		p := s.links[slot]
		v := s.observer(p)
		p.recipient.X, v.login.State.X = x, x
		if !s.world.Objects.Move(v.presence.Object, cell(p)) {
			t.Fatal("position")
		}
	}
	r := gameplayRouter(s)
	send := func(slot int, now int64, line string) string {
		t.Helper()
		p := s.links[slot]
		result, out := r.route(p.entry, p.owner, []byte(line), time.Unix(now, 0))
		if result != handled {
			t.Fatal(line, result)
		}
		return string(out)
	}
	start := "ylGN " + protocol.Escape("a b") + " sale " + protocol.Escape("20|"+strings.Repeat("0|", 19)+"30|0|0|0|0") + " \n"
	browse := Numbers("ElVN", int32(a.presence.Object.Number()))
	return s, a, move, send, start, browse
}

func TestStallListing(t *testing.T) {
	s, a, move, send, start, browse := stallFixture(t)
	b := s.observer(s.links[1])
	reject := Numbers("Tmrx", 100)
	for _, line := range []string{"ylGN x y 1 \n", strings.Replace(start, "20|", "10001|", 1), strings.Replace(start, "sale", strings.Repeat("x", 65), 1)} {
		if got := send(0, 100, line); got != reject || a.stallID != 0 {
			t.Fatal("invalid listing", got)
		}
	}
	a.login.State.DataFlags1 = 0x4f8
	if got := send(0, 100, start); got != Numbers("SkBD", 88)+Numbers("Tmrx", 0) || len(s.stalls) != 1 {
		t.Fatal("start", got)
	}
	if got := send(1, 100, browse); !strings.HasPrefix(got, "ft 1 ") {
		t.Fatal("distance", got)
	}
	move(1, 40)
	if got := send(1, 100, start); got != Numbers("Tmrx", 1) {
		t.Fatal("occupied", got)
	}
	move(1, 41)
	s.cfg.primary["stallmax"] = "1"
	if got := send(1, 100, start); got != Numbers("Tmrx", 4) {
		t.Fatal("capacity", got)
	}
	if got := send(1, 100, browse); !strings.Contains(got, " a\\Sb sale 01|20|8|") || !strings.Contains(got, " 1|30|0|1|") || !strings.HasSuffix(got, "0|2000|5|3|00| \n") || b.browse.id != a.stallID {
		t.Fatal("list", got)
	}
	if got := send(1, 101, browse); !strings.HasPrefix(got, "ft 3 ") {
		t.Fatal("rate", got)
	}
	if got := send(1, 102, Numbers("ElVN", -1)); got != "" || b.browse.id != 0 {
		t.Fatal("invalid", got)
	}
	send(1, 102, browse)
	old := a.stallID
	if got := send(0, 102, "JMh \n"); got != Numbers("KXhH", 0) || b.browse.id != 0 || len(s.stalls) != 0 {
		t.Fatal("close", got)
	}
	if got := send(0, 105, start); got != Numbers("Tmrx", 3) {
		t.Fatal("cooldown", got)
	}
	send(0, 106, start)
	if a.stallID == 0 || a.stallID == old || b.browse.id != 0 {
		t.Fatal("reopen")
	}
}

func TestStallPurchase(t *testing.T) {
	s, a, move, send, start, browse := stallFixture(t)
	b, c := s.observer(s.links[1]), s.observer(s.links[2])
	item, pet := a.login.Items[8], a.login.Pets[0]
	ih, ph := a.presence.Items[0], a.presence.Pets[0]
	a.petEat[0] = 321
	move(1, 41)
	move(2, 39)
	send(0, 100, start)
	send(1, 100, browse)
	send(2, 100, browse)
	buy := func(i int, slot, code int32, extra string) {
		t.Helper()
		got := send(i, 101, Numbers("wAo", slot))
		want := Numbers("Yx", code)
		if code == 0 {
			if !strings.HasSuffix(got, extra+want) || strings.Count(got, "aPc ") != 1 {
				t.Fatal("purchase", slot, got)
			}
		} else if got != want+extra {
			t.Fatal(i, slot, got, want+extra)
		}
	}
	buy(1, 6, 100, "")
	buy(1, 9, 6, "")
	b.login.State.ItemLimit = 8
	buy(1, 8, 3, "")
	b.login.State.ItemLimit = 28
	b.login.State.Gold = 19
	buy(1, 8, 5, "")
	b.login.State.Gold = 100
	a.login.State.Gold = 9981
	buy(1, 8, 7, textPacket("Zd", "limit 20"))
	a.login.State.Gold = 0
	for i := 0; i < 5; i++ {
		b.login.Pets[i] = &character.Pet{}
	}
	buy(1, 0, 4, "")
	clear(b.login.Pets)
	pet.Fields[8] = 16
	buy(1, 0, 100, textPacket("Zd", "level bird"))
	pet.Fields[8] = 1
	move(1, 42)
	buy(1, 8, 100, "")
	move(1, 41)
	buy(1, 8, 100, "")
	send(1, 102, browse)
	item.Fields[16], a.login.State.Penalty = 1, 6
	buy(1, 8, 9, "")
	item.Fields[16], a.login.State.Penalty = 0, 0
	if a.login.State.Gold != 0 || b.login.State.Gold != 100 || a.login.Items[8] != item || b.login.Items[8] != nil || a.login.Pets[0] != pet {
		t.Fatal("rejected transfer")
	}
	send(1, 104, browse)
	buy(1, 8, 0, textPacket("Zd", "bought card 20"))
	buy(2, 8, 8, "")
	send(2, 106, browse)
	buy(1, 0, 0, textPacket("Zd", "bought bird 30"))
	buy(2, 0, 10, "")
	i, ok := s.world.Item(ih)
	j, found := s.world.Pet(ph)
	if !ok || !found || i.Owner != b.presence.Actor || j.Owner != b.presence.Actor || b.login.Items[8] != item || b.login.Pets[0] != pet || pet.Text[2] != b.login.State.CDKey || b.petEat[0] != 321 || a.petEat[0] != 0 {
		t.Fatal("ownership")
	}
	if got := send(2, 108, browse); !strings.HasSuffix(got, " 0|| 0| \n") {
		t.Fatal("sold listing", got)
	}
	s.removePlayer(s.links[0].entry.ID, a)
	for _, m := range []*player{a, b, c} {
		l := reloadExchange(t, m)
		expected := int32(50)
		if m == c {
			expected = 100
		}
		if l.State.Gold != expected || (l.Items[8] != nil) != (m == b) || (l.Pets[0] != nil) != (m == b) {
			t.Fatal("reloaded assets", l.State.Gold, l.Items[8], l.Pets)
		}
	}
}

func TestStallToBankReload(t *testing.T) {
	s, seller, move, send, start, browse := stallFixture(t)
	move(1, 41)
	buyer := s.observer(s.links[1])
	buyer.login.State.MaxPoolItemHaveLimit = 20
	buyer.login.State.MaxPoolPetHaveLimit = 5
	buyer.login.Bank = map[int]*character.Item{}
	buyer.login.BankPets = map[int]*character.Pet{}
	seller.petEat[0] = 321
	item, pet := seller.login.Items[8], seller.login.Pets[0]
	send(0, 100, start)
	send(1, 100, browse)
	for _, slot := range []int32{8, 0} {
		if got := send(1, 101, Numbers("wAo", slot)); !strings.HasSuffix(got, Numbers("Yx", 0)) {
			t.Fatal("purchase", slot, got)
		}
	}
	send(0, 102, "JMh \n")
	if got := send(1, 103, Numbers("rh", 0)); got == "" {
		t.Fatal("bank closed")
	}
	command := func(op string) string {
		t.Helper()
		return send(1, 104, strings.TrimSuffix(Numbers("xD", 41, 30, 339, int32(buyer.presence.Object.Number()), 0), "\n")+op+" \n")
	}
	for _, op := range []string{"I|8|100", "P|0|100", "G|10"} {
		if got := command(op); got == "" || strings.Contains(got, "%!") {
			t.Fatal("deposit", op, got)
		}
	}
	if buyer.login.Bank[0] != item || buyer.login.BankPets[0] != pet || buyer.petEat[0] != 0 || pet.Fields[46] != 217 {
		t.Fatal("bank ownership", pet.Fields[46])
	}
	for _, op := range []string{"I|8|100", "P|0|100"} {
		if got := command(op); got != "" {
			t.Fatal("duplicate deposit", op, got)
		}
	}
	a, b := reloadExchange(t, seller), reloadExchange(t, buyer)
	if a.State.Gold != 50 || b.State.Gold != 40 || b.State.PoolGold != 10 || a.Items[8] != nil || a.Pets[0] != nil || b.Items[8] != nil || b.Pets[0] != nil {
		t.Fatal("balances", a.State.Gold, b.State.Gold, b.State.PoolGold)
	}
	if stored := b.Bank[0]; stored == nil || stored.Fields[0] != item.Fields[0] || stored.Fields[9] != item.Fields[9] {
		t.Fatal("stored item", stored)
	}
	if stored := b.BankPets[0]; stored == nil || stored.Text[0] != "bird" || stored.Text[2] != b.State.CDKey || stored.Fields[46] != 217 {
		t.Fatal("stored pet", stored)
	}
}

func TestStallRelease(t *testing.T) {
	for _, disconnect := range []bool{false, true} {
		s, a, move, send, start, browse := stallFixture(t)
		move(1, 40)
		move(2, 41)
		b, c := s.observer(s.links[1]), s.observer(s.links[2])
		send(0, 100, start)
		send(2, 100, browse)
		if c.browse.id == 0 {
			t.Fatal("missing target")
		}
		id := s.links[0].entry.ID
		if disconnect {
			s.saves.table = s.table
			s.links[0].entry.Closing = true
			if err := s.step(game.Tick{Wall: time.Unix(0, 0)}); err != nil || s.links[0] != nil {
				t.Fatal("disconnect", err)
			}
		} else {
			send(0, 101, "JMh \n")
		}
		if a.stallID != 0 || a.stall != nil || len(s.stalls) != 0 || c.browse.id != 0 {
			t.Fatal("leaked stall", disconnect)
		}
		if got := send(1, 102, start); got != Numbers("SkBD", 0)+Numbers("Tmrx", 0) {
			t.Fatal("reuse", got)
		}
		if disconnect {
			s.removePlayer(id, a)
		} else {
			send(0, 102, "JMh \n")
		}
		if s.stalls[cell(s.links[1])] != b || len(s.stalls) != 1 {
			t.Fatal("double release")
		}
		if got := send(2, 103, Numbers("wAo", 8)); got != Numbers("Yx", 100) || c.login.State.Gold != 100 || a.login.Items[8] == nil {
			t.Fatal("stale purchase", got)
		}
		if !disconnect {
			send(1, 104, "JMh \n")
			send(0, 106, start)
			if got := send(2, 107, Numbers("wAo", 8)); got != Numbers("Yx", 100) || a.login.Items[8] == nil {
				t.Fatal("stale purchase after reopen", got)
			}
		}
	}
}
