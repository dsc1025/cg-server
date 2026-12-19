package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"strings"
	"testing"
	"time"
)

func TestTradePairFields(t *testing.T) {
	raw := "4294967298|-4294967297| +8x|2147483648|" + strings.Repeat(" ", 126) + "27|" + strings.Repeat(" ", 1022) + "38|4"
	pairs := tradePairs(protocol.Escape(raw))
	if len(pairs) != 3 || pairs[0] != [2]int{2, -1} || pairs[1] != [2]int{8, -2147483648} || pairs[2] != [2]int{2, 3} {
		t.Fatal(pairs)
	}
}

func TestTradeRequestLifecycle(t *testing.T) {
	s, a, _ := cardFixture(t, "")
	p, q := s.links[0], s.links[1]
	b := s.observer(q)
	s.cfg.messages[1385], s.cfg.messages[1386], s.cfg.messages[1387], s.cfg.messages[1389] = "cancel", "done", "failed", "%s cannot take %s"
	a.login.State.Dir, a.login.State.Gold = 2, 100
	b.login.State.Dir, b.login.State.Gold, b.login.State.Level = 6, 20, 10
	b.login.State.DataFlags1 |= 0x80
	b.login.State.ItemLimit = 28
	b.login.Items = make([]*character.Item, 28)
	b.login.Pets = make(map[int]*character.Pet)
	item := a.login.Items[8]
	item.Fields[54] = 1
	pet := &character.Pet{Fields: [73]int32{0: 3, 8: 15}, Text: [5]string{"bird", "sky", a.login.State.CDKey}}
	if !s.world.EditAssets(a.presence, &a.login, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{2: pet}
		return true
	}) {
		t.Fatal("install pet")
	}
	a.petEat[2] = 250
	itemID, petID := a.presence.Items[0], a.presence.Pets[0]
	r := router{handlers: map[string]handler{"trade_targets": s.receiveTrade}}
	send := func(peer *link, line string) string {
		t.Helper()
		result, out := r.route(peer.entry, peer.owner, []byte(line), time.Unix(100, 0))
		if result != handled {
			t.Fatal(line, result)
		}
		return string(out)
	}
	move := func(x int32) {
		t.Helper()
		if !s.world.Objects.Move(b.presence.Object, game.Cell{Floor: 1, X: x, Y: 30}) {
			t.Fatal("position")
		}
		b.login.State.X, q.recipient.X = x, x
	}
	offer := "aiAb " + protocol.Escape("8|0") + " " + protocol.Escape("2|0") + " " + protocol.Number(30) + " \n"
	counter := "aiAb   " + protocol.Number(5) + " \n"
	confirm := Numbers("OU", 1)
	start := func() {
		t.Helper()
		move(42)
		if out := send(p, "ixH \n"); out != textPacket("Cxo", b.login.State.Name+"|") {
			t.Fatal("targets", out)
		}
		send(p, Numbers("QeuC", 0))
		send(p, offer)
		send(q, counter)
		if a.trade.partner != q.entry.ID || b.trade.partner != p.entry.ID || a.trade.phase != 1 || b.trade.phase != 1 ||
			len(a.trade.offer.Items) != 1 || len(a.trade.offer.Pets) != 1 || a.trade.offer.Gold != 30 || b.trade.offer.Gold != 5 {
			t.Fatal("offer", a.trade.offer, b.trade.offer)
		}
	}
	unchanged := func() {
		t.Helper()
		i, itemOK := s.world.Item(itemID)
		j, petOK := s.world.Pet(petID)
		if a.trade.partner != (session.ID{}) || b.trade.partner != (session.ID{}) || a.login.Items[8] != item || b.login.Items[8] != nil ||
			a.login.Pets[2] != pet || len(b.login.Pets) != 0 || a.petEat[2] != 250 || b.petEat[0] != 0 || a.login.State.Gold != 100 || b.login.State.Gold != 20 ||
			!itemOK || !petOK || i.Owner != a.presence.Actor || j.Owner != a.presence.Actor || pet.Text[2] != a.login.State.CDKey {
			t.Fatal("failed exchange changed ownership")
		}
	}
	cancel := textPacket("Zd", "cancel") + Numbers("We", 0)
	reject := textPacket("Zd", "failed") + cancel
	start()
	send(p, confirm)
	s.removePlayer(q.entry.ID, b)
	if send(p, confirm) != "" {
		t.Fatal("confirmation after disconnect")
	}
	unchanged()
	start()
	if out := send(q, "suI \n"); out != cancel {
		t.Fatal("cancel", out)
	}
	unchanged()
	start()
	send(p, confirm)
	move(43)
	if out := send(q, confirm); out != cancel {
		t.Fatal("distance", out)
	}
	unchanged()
	start()
	send(p, confirm)
	b.login.State.Level = 9
	if out := send(q, confirm); out != textPacket("Zd", b.login.State.Name+" cannot take sky")+reject {
		t.Fatal("pet level", out)
	}
	b.login.State.Level = 10
	unchanged()
	start()
	send(p, confirm)
	a.login.State.Penalty = 6
	if out := send(q, confirm); out != reject {
		t.Fatal("late recalculation failure", out)
	}
	a.login.State.Penalty = 0
	unchanged()
	start()
	send(p, confirm)
	send(q, counter)
	send(q, confirm)
	if a.trade.phase != 1 || b.trade.phase != 2 || a.login.Items[8] != item {
		t.Fatal("revised offer requires confirmation")
	}
	if out := send(p, confirm); !strings.HasSuffix(out, textPacket("Zd", "done")+Numbers("We", 2)) {
		t.Fatal("commit", out)
	}
	i, itemOK := s.world.Item(itemID)
	j, petOK := s.world.Pet(petID)
	if send(p, confirm) != "" || send(q, confirm) != "" || a.login.State.Gold != 75 || b.login.State.Gold != 45 ||
		a.login.Items[8] != nil || b.login.Items[8] != item || a.login.Pets[2] != nil || b.login.Pets[0] != pet || pet.Text[2] != b.login.State.CDKey ||
		a.petEat[2] != 0 || b.petEat[0] != 250 || !itemOK || !petOK || i.Owner != b.presence.Actor || j.Owner != b.presence.Actor || j.Slot != 0 {
		t.Fatal("exchange or repeated confirmation")
	}
	for _, m := range []*player{a, b} {
		l := reloadExchange(t, m)
		if l.State.Gold != m.login.State.Gold || (l.Items[8] != nil) != (m == b) || (l.Pets[0] != nil) != (m == b) || l.Pets[2] != nil {
			t.Fatal("reloaded trade assets", l.State.Gold, l.Items[8], l.Pets)
		}
	}
}

func reloadExchange(t *testing.T, m *player) *character.Login {
	t.Helper()
	m.bundle.Main[265] = storage.Cell{Text: string(m.lock.Key.Account), Valid: true}
	m.bundle.Main[49] = storage.Cell{Text: "1", Valid: true}
	m.login.Bank, m.login.BankPets = map[int]*character.Item{}, map[int]*character.Pet{}
	snap, err := m.bundle.LoginSnapshot(m.lock.Key, &m.login, m.login.State, m.petEat)
	if err != nil {
		t.Fatal(err)
	}
	selected := storage.Selected{Lock: m.lock, Bundle: snap.Copy(), Limits: storage.Limits{Skills: 15, Bag: 28, BankItems: 20, BankPets: 5}}
	l, err := selected.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	return l
}

func TestTradeNotifications(t *testing.T) {
	for _, mode := range []string{"first", "second", "cancel", "disconnect", "rollback"} {
		t.Run(mode, func(t *testing.T) {
			s, clients := visibilityServer(t)
			s.saves.table = s.table
			s.cfg.data.Skills = &resource.Skills{}
			s.cfg.data.Crafting = &resource.Crafting{}
			s.cfg.messages = map[int32]string{1385: "cancel", 1386: "done", 1387: "failed"}
			players := [2]*player{s.observer(s.links[0]), s.observer(s.links[1])}
			for i, v := range players {
				v.login.State.ItemLimit, v.login.State.Gold, v.login.State.Level = 28, 100, 10
				v.login.Items = make([]*character.Item, 28)
				v.login.Pets = map[int]*character.Pet{}
				v.login.State.Dir = int32(2 + 4*i)
				v.login.State.DataFlags1 = 0x80
			}
			q := s.links[1]
			q.recipient.X, players[1].login.State.X = 41, 41
			if !s.world.Objects.Move(players[1].presence.Object, cell(q)) {
				t.Fatal("move")
			}
			r := router{handlers: map[string]handler{"trade_targets": s.receiveTrade}}
			send := func(i int, line string) {
				t.Helper()
				p := s.links[i]
				result, out := r.route(p.entry, p.owner, []byte(line), time.Unix(100, 0))
				if result != handled {
					t.Fatal(line, result)
				}
				if len(out) > 0 {
					s.sendSelection(p, out)
				}
			}
			send(0, "ixH \n")
			send(0, Numbers("QeuC", 0))
			send(0, "aiAb   "+protocol.Number(30)+" \n")
			send(1, "aiAb   "+protocol.Number(5)+" \n")
			want := [2]string{
				textPacket("Cxo", "b|") + Numbers("hJq", 5) + "NdM \n",
				"ms a " + protocol.Number(10) + " \n" + Numbers("hJq", 30) + "NdM \n",
			}
			first := 0
			if mode == "second" {
				first = 1
			}
			confirm := Numbers("OU", 1)
			send(first, confirm)
			want[1-first] += Numbers("We", 1)
			gold := [2]int32{100, 100}
			cancel := textPacket("Zd", "cancel") + Numbers("We", 0)
			switch mode {
			case "cancel":
				send(1, "suI \n")
				want[0] += cancel
				want[1] += cancel
			case "disconnect":
				q.entry.Closing = true
				if err := s.step(game.Tick{Wall: time.Unix(0, 0)}); err != nil {
					t.Fatal(err)
				}
				want[0] += cancel
			case "rollback":
				players[0].login.State.Penalty = 6
				send(1, confirm)
				players[0].login.State.Penalty = 0
				for i := range want {
					want[i] += textPacket("Zd", "failed") + cancel
				}
			default:
				send(1-first, confirm)
				gold = [2]int32{75, 125}
				for i := range want {
					want[i] += maskedNumbers("aPc", 0x8000000, gold[i]) + textPacket("Zd", "done") + Numbers("We", 2)
				}
			}
			for i, v := range players {
				if v.trade.partner != (session.ID{}) || v.login.State.Gold != gold[i] || reloadExchange(t, v).State.Gold != gold[i] {
					t.Fatal("balance", i, v.login.State.Gold)
				}
				if s.links[i] == nil {
					continue
				}
				send(i, confirm)
				s.sendSelection(s.links[i], []byte("end\n"))
				want[i] += "end\n"
				buf := make([]byte, len(want[i]))
				if _, err := io.ReadFull(clients[i], buf); err != nil || string(buf) != want[i] {
					t.Fatalf("peer %d got %q want %q %v", i, buf, want[i], err)
				}
			}
		})
	}
}

func TestTradePetConfirmation(t *testing.T) {
	gear := &character.Item{Fields: [79]int32{0: 101, 65: 9}}
	pet := &character.Pet{Equipment: [5]*character.Item{gear}, Text: [5]string{"pet"}}
	var v player
	v.login.Pets = map[int]*character.Pet{2: pet}
	v.trade.offer.Pets = []int{2}
	v.trade.pets = []offeredPet{snapshotOfferedPet(pet)}
	if !v.validTrade() {
		t.Fatal("original offer")
	}
	pet.Text[1] = "changed"
	if v.validTrade() {
		t.Fatal("renamed pet")
	}
	pet.Text[1] = ""
	pet.Skills[0] = 123
	if v.validTrade() {
		t.Fatal("changed skill")
	}
	pet.Skills[0] = 0
	gear.Fields[65]--
	if v.validTrade() {
		t.Fatal("changed durability")
	}
	v.trade.pets[0] = snapshotOfferedPet(pet)
	if !v.validTrade() {
		t.Fatal("updated offer")
	}
	copyGear := *gear
	pet.Equipment[0] = &copyGear
	if v.validTrade() {
		t.Fatal("replaced equipment")
	}
	pet.Equipment[0] = gear
	pet.Fields[56] = 2
	if v.validTrade() {
		t.Fatal("pet in transit")
	}
	delete(v.login.Pets, 2)
	if v.validTrade() {
		t.Fatal("missing pet")
	}
}
