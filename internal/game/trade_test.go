package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
)

func TestTradeFullPool(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 2, Items: 3, Pets: 2, Objects: 2, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	var players [2]*Presence
	var sides [2]character.TradeSide
	for i, key := range []string{"a", "b"} {
		l := &character.Login{State: character.State{CDKey: key, Registration: 5, WhichType: 1, Level: 2, Floor: 1, X: int32(i), Gold: 10, ItemLimit: 9}, Items: make([]*character.Item, 9), Pets: make(map[int]*character.Pet)}
		l.Items[8] = &character.Item{Fields: [79]int32{0: int32(i), 54: 1}}
		l.Pets[0] = &character.Pet{Fields: [73]int32{0: 3, 8: 7}, Text: [5]string{2: key}}
		p, ok := w.Enter(session.ID{Slot: i, Serial: 1}, character.Key{Account: character.AccountID(key), Registration: 5}, l)
		if !ok {
			t.Fatal("enter")
		}
		players[i] = p
		sides[i] = character.TradeSide{Login: l, Offer: character.TradeOffer{Items: []int{8}, Pets: []int{0}, Gold: int32(i)}, Eat: [5]int32{int32(i + 1)}}
	}
	a, b := sides[0].Login, sides[1].Login
	item, pet := players[0].Items[0], players[0].Pets[0]
	edit := func(abort bool) bool {
		return w.EditPair(players[0], a, players[1], b, func(a, b *character.Login) bool {
			plan := sides
			if !character.ExchangeTrade(&plan[0], &plan[1], 1) {
				return false
			}
			if plan[0].Eat[0] != 2 || plan[1].Eat[0] != 1 {
				t.Fatal("food timer")
			}
			if abort {
				a.Items[8] = b.Items[8]
			}
			return true
		})
	}
	if edit(true) || a.State.Gold != 10 || b.State.Gold != 10 || b.Pets[0].Text[2] != "b" || a.Items[8].Fields[0] != 0 {
		t.Fatal("rollback")
	}
	if !edit(false) || a.State.Gold != 11 || b.State.Gold != 9 || b.Items[8].Fields[0] != 0 {
		t.Fatal("exchange")
	}
	i, ok := w.Item(item)
	if !ok || i.Owner != players[1].Actor || i.Item != b.Items[8] {
		t.Fatal("item owner")
	}
	v, ok := w.Pet(pet)
	if !ok || v.Owner != players[1].Actor || v.Pet != b.Pets[0] || v.Pet.Text[2] != "b" {
		t.Fatal("pet owner")
	}
}
