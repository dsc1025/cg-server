package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
	"strings"
	"testing"
)

func TestNPCShopBuy(t *testing.T) {
	s, v, n, send := shopFixture(t)
	p := s.links[0]
	obj := int32(n.Object.Number())
	order := func(text string) string {
		send("hi")
		shopReply(t, s, p, 333, obj, 0, "1")
		return shopReply(t, s, p, 335, obj, 0, text)
	}
	a := &v.login.State
	a.Gold = 119
	first := s.world.Product(n, 0)
	for _, bad := range []string{"0|2", "0|1|", "0|1|1|1", "0|0", "0|2147483648", "0|-1"} {
		if result := order(bad); !strings.Contains(result, "BZ ") || strings.Contains(result, "again") || a.Gold != 119 || v.login.Items[9] != nil || s.world.Product(n, 0) != first {
			t.Fatal(bad, result)
		}
	}
	a.ItemLimit = 9
	if result := order("0|1"); !strings.Contains(result, "背包空间不足") || a.Gold != 119 || v.login.Items[9] != nil {
		t.Fatal("full bag")
	}
	a.Gold, a.ItemLimit = 500, 28
	out := order("0|3")
	if !strings.Contains(out, "again") || !strings.Contains(out, "aPc ") || !strings.Contains(out, "rU ") || a.Gold != 320 || v.login.Items[9] != first || first.Fields[9] != 3 {
		t.Fatal(out, a.Gold)
	}
	second := s.world.Product(n, 0)
	if second == nil || second == first || second.Fields[63] != 1 || second.Fields[9] != 1 {
		t.Fatal("replacement")
	}
	if shopReply(t, s, p, 335, obj, 0, "0|1") != "" || a.Gold != 320 {
		t.Fatal("duplicate")
	}
	q := s.links[1]
	other := s.observer(q)
	other.login.State.X, q.recipient.X = 43, 43
	s.world.Objects.Move(other.presence.Object, cell(q))
	other.login.State.Gold, other.login.State.ItemLimit = 200, 28
	other.login.Items = make([]*character.Item, 28)
	s.shopList(q, other, n, true, 102)
	shopReply(t, s, q, 335, obj, 0, "0|2")
	if other.login.Items[8] != second || other.login.State.Gold != 80 || s.world.Product(n, 0) != nil {
		t.Fatal("second buyer or exhausted pool", other.login.Items[8] == second, other.login.State.Gold, s.world.Usage(), q.entry.Closing, q.recipient)
	}
	if updates, reason := s.shopBuy(v, n, []int{0}, "0|1", 103); updates != "" || reason == "" || a.Gold != 320 {
		t.Fatal("empty stock")
	}
}

func TestNPCShopSell(t *testing.T) {
	s, v, n, send := shopFixture(t)
	p := s.links[0]
	obj := int32(n.Object.Number())
	a := &v.login.State
	a.Gold = 500
	s.shopBuy(v, n, []int{0}, "0|4", 100)
	i := v.login.Items[9]
	i.Fields[66] = 2
	send("hi")
	shopReply(t, s, p, 333, obj, 0, "2")
	out := shopReply(t, s, p, 334, obj, 0, "9|1")
	if !strings.Contains(out, "aPc ") || a.Gold != 285 || i.Fields[9] != 2 {
		t.Fatal(out, a.Gold)
	}
	if shopReply(t, s, p, 334, obj, 0, "9|1") != "" || a.Gold != 285 || i.Fields[9] != 2 {
		t.Fatal("duplicate")
	}
	shopReply(t, s, p, 333, obj, 0, "2")
	out = shopReply(t, s, p, 334, obj, 0, "9|1|10|1")
	if !strings.Contains(out, "部分成交") || !strings.Contains(out, "rU ") || !strings.Contains(out, "aPc ") || v.login.Items[9] != nil || a.Gold != 310 {
		t.Fatal("partial sale", out, a.Gold)
	}
	if l := reloadShopLogin(t, v); l.State.Gold != 310 || l.Items[9] != nil || l.Items[8] == nil {
		t.Fatal("partial sale reload")
	}
	i = v.login.Items[8]
	i.Fields[56], i.Fields[63], i.Fields[66] = 1, 0, 1
	s.shopSell(v, n, "8|2", 104)
	if a.Gold != 311 || v.login.Items[8] != nil {
		t.Fatal("unidentified")
	}
}

func TestNPCShopReload(t *testing.T) {
	s, v, n, _ := shopFixture(t)
	v.login.State.Gold = 500
	s.shopBuy(v, n, []int{0}, "0|2", 100)
	l := reloadShopLogin(t, v)
	if l.State.Gold != 380 || l.Items[9] == nil || l.Items[9].Fields[0] != 100 || l.Items[9].Fields[9] != 2 {
		t.Fatal("reload")
	}
}

func reloadShopLogin(t *testing.T, v *player) *character.Login {
	t.Helper()
	v.bundle.Main[265] = storage.Cell{Text: "a", Valid: true}
	v.bundle.Main[49] = storage.Cell{Text: "1", Valid: true}
	v.login.Bank = map[int]*character.Item{}
	v.login.Pets, v.login.BankPets = map[int]*character.Pet{}, map[int]*character.Pet{}
	snap, err := v.bundle.LoginSnapshot(v.lock.Key, &v.login, v.login.State, [5]int32{})
	if err != nil {
		t.Fatal(err)
	}
	selected := storage.Selected{Lock: v.lock, Bundle: snap.Copy(), Limits: storage.Limits{Skills: 15, Bag: 28, BankItems: 20, BankPets: 5}}
	l, err := selected.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	return l
}

func TestNPCShopStockGap(t *testing.T) {
	s, v, n, send := shopStockFixture(t, "100|100|-1")
	v.login.State.Gold = 500
	p := s.links[0]
	obj := int32(n.Object.Number())
	second := s.world.Product(n, 1)
	send("hi")
	shopReply(t, s, p, 333, obj, 0, "1")
	shopReply(t, s, p, 335, obj, 0, "0|1")
	if second == nil || s.world.Product(n, 0) != nil || v.login.State.Gold != 440 {
		t.Fatal("first product not exhausted")
	}
	list := s.shopList(p, v, n, true, 102)
	if strings.Count(list, "药") != 1 {
		t.Fatal("remaining product missing", list)
	}
	shopReply(t, s, p, 335, obj, 0, "0|1")
	if v.login.Items[10] != second || v.login.State.Gold != 380 {
		t.Fatal("wrong product or price after stock gap")
	}
}

func TestNPCShopPartialRefill(t *testing.T) {
	s, v, n, send := shopStockFixture(t, "100|100|-1")
	v.login.State.Gold = 500
	p := s.links[0]
	obj := int32(n.Object.Number())
	first, second := s.world.Product(n, 0), s.world.Product(n, 1)
	if first == nil || second == nil || s.world.HasItemSpace() {
		t.Fatal("pool setup", s.world.Usage())
	}
	send("hi")
	if !p.entry.HasWindow(obj, 333) {
		t.Fatal("menu")
	}
	shopReply(t, s, p, 333, obj, 0, "1")
	if !p.entry.HasWindow(obj, 335) {
		t.Fatal("buy list")
	}
	out := shopReply(t, s, p, 335, obj, 0, "0|5|1|2")
	if !strings.Contains(out, "部分成交") || !strings.Contains(out, "aPc ") || strings.Count(out, "rU ") != 2 || v.login.State.Gold != 140 || v.login.Items[9] != first || v.login.Items[10] != second || v.login.Items[11] != nil || first.Fields[9] != 4 || second.Fields[9] != 2 || s.world.Product(n, 0) != nil || s.world.Product(n, 1) != nil {
		t.Fatal("partial delivery", out, v.login.State.Gold)
	}
	l := reloadShopLogin(t, v)
	if l.State.Gold != 140 || l.Items[9] == nil || l.Items[10] == nil || l.Items[9].Fields[9] != 4 || l.Items[10].Fields[9] != 2 || l.Items[11] != nil {
		t.Fatal("partial buy reload")
	}
}

func TestNPCShopStackSplit(t *testing.T) {
	s, v, n, _ := shopFixture(t)
	v.login.State.Gold = 500
	v.login.State.ItemLimit = 10
	if updates, reason := s.shopBuy(v, n, []int{0}, "0|5", 100); updates != "" || reason == "" || v.login.State.Gold != 500 || v.login.Items[9] != nil {
		t.Fatal("stack preflight")
	}
	v.login.State.ItemLimit = 28
	s.shopBuy(v, n, []int{0}, "0|5", 100)
	if v.login.State.Gold != 200 || v.login.Items[9] == nil || v.login.Items[10] == nil || v.login.Items[9].Fields[9] != 4 || v.login.Items[10].Fields[9] != 1 {
		t.Fatal("stack split")
	}
}
