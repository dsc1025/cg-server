package app

import (
	"fmt"
	"math"
	"slices"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

func (c *gmCall) exchangeBank() string {
	reason := "invalid item slots"
	if c.name == "exchangegold" {
		reason = "invalid deposit or withdrawal"
	} else if c.name == "exchangepet" {
		reason = "invalid pet slots"
	}
	args := strings.Fields(c.args)
	if len(args) != 2 {
		return c.fail(reason)
	}
	x, ok := gmNumber(args[0])
	y, valid := gmNumber(args[1])
	if !ok || !valid {
		return c.fail(reason)
	}
	if c.name == "exchangegold" {
		return c.exchangeGold(x, y)
	}
	if c.name == "exchangepet" {
		return c.exchangePet(int(x), int(y))
	}
	return c.exchangeItem(int(x), int(y))
}

func (c *gmCall) exchangePet(slot, bank int) string {
	s, v := c.s, c.v
	l := &v.login
	if slot >= 5 || bank >= min(v.limits.BankPets, int(l.State.MaxPoolPetHaveLimit)) || bank > math.MaxInt32-100 {
		return c.fail("invalid pet slots")
	}
	c.target += fmt.Sprintf(" carried=%d bank=%d", slot, bank)
	if s.cfg.data == nil || s.cfg.data.Skills == nil {
		return c.fail("pet data unavailable")
	}
	old, next := l.Pets[slot], l.BankPets[bank]
	if old != nil && (old == next || v.walk.riding && int(l.State.DefaultPet) == slot) {
		return c.fail("pet exchange rejected")
	}
	var out string
	deadline := v.petEat[slot]
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		if old != next {
			deadline = bankPetDeadline(old, next, deadline, uint32(c.q.now.Unix()))
			delete(l.Pets, slot)
			delete(l.BankPets, bank)
			if old != nil {
				if l.BankPets == nil {
					l.BankPets = make(map[int]*character.Pet)
				}
				l.BankPets[bank] = old
			}
			if next != nil {
				var highest int32
				for i, n := range l.State.PetSequences {
					if l.Pets[i] != nil {
						highest = max(highest, n)
					}
				}
				l.State.PetSequences[slot] = highest + 1
				if l.Pets == nil {
					l.Pets = make(map[int]*character.Pet)
				}
				l.Pets[slot] = next
			}
		}
		var err error
		out, err = s.petStatePackets(l, slot, false)
		return err == nil
	}) {
		return c.fail("pet exchange rejected")
	}
	v.petEat[slot] = deadline
	if old != next {
		out += s.clearPetDisplay(c.p, v, slot)
	}
	return out + textPacket("Zd", fmt.Sprintf("Carried pet slot %d exchanged with bank slot %d.", slot, bank))
}

func (c *gmCall) exchangeGold(deposit, withdraw int32) string {
	a := &c.v.login.State
	if deposit > a.Gold || withdraw > a.PoolGold {
		return c.fail("insufficient gold")
	}
	cfg := c.s.cfg.primary
	limit := int64(max(1, cfg.Integer("maxgoldhave", 1)) * 10000)
	bankLimit := min(int64(math.MaxInt32), int64(max(1, cfg.Integer("maxpoolgoldhave", 100)))*10000)
	total := int64(a.Gold) + int64(a.PoolGold)
	if limit < 0 || total > limit+bankLimit {
		return c.fail("gold limits or status unavailable")
	}
	carried := min(limit, max(total-bankLimit, int64(a.Gold-deposit)+int64(withdraw)))
	bank := total - carried
	c.target += fmt.Sprintf(" gold=%d->%d bank=%d->%d", a.Gold, carried, a.PoolGold, bank)
	a.Gold, a.PoolGold = int32(carried), int32(bank)
	return maskedNumbers("aPc", 0x8000000, a.Gold) + textPacket("Zd", fmt.Sprintf("Carried gold: %d. Bank gold: %d.", carried, bank))
}

func (c *gmCall) exchangeItem(slot, bank int) string {
	v, s := c.v, c.s
	l := &v.login
	if slot >= len(l.Items) {
		return c.fail("invalid item slots")
	}
	c.target += fmt.Sprintf(" carried=%d bank=%d", slot, bank)
	if slot >= int(l.State.ItemLimit) || bank >= min(v.limits.BankItems, int(l.State.MaxPoolItemHaveLimit)) || l.Bank == nil {
		return c.fail("invalid item slots")
	}
	held, stored := l.Items[slot], l.Bank[bank]
	if held != nil && held == stored {
		return c.fail("invalid item slots")
	}
	affects := func(i *character.Item) bool { return i != nil && i.Fields[63] != 0 && i.Fields[16] != 0 }
	recalc := affects(held) || affects(stored)
	var out string
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Items[slot] = stored
		if held == nil {
			delete(l.Bank, bank)
		} else {
			l.Bank[bank] = held
		}
		view := inventoryView{s.cfg, l, int32(c.q.now.Unix())}
		if stored != nil {
			stored.StartTimer(s.cfg.data.Crafting, view.now)
		}
		if slot < 8 || (slot-8)/20 == v.inventoryPage {
			out = view.slots(v.inventoryPage, slot)
		}
		if recalc {
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return false
			}
			out += periodicStatus(l)
		}
		return true
	}) {
		return c.fail("item exchange rejected")
	}
	if recalc && guildParty(v) {
		ids := s.partyIDs(c.p, v)
		leader := s.saves.players[ids[0]]
		if leader != nil {
			pos := slices.Index(leader.walk.members[:], c.p.entry.ID) + 1
			packet := partyMember(pos, v)
			for _, id := range ids {
				p := s.links[id.Slot]
				if p != c.p && s.observer(p) != nil && p.entry.ID == id {
					s.sendSelection(p, []byte(packet))
				}
			}
		}
	}
	return out + textPacket("Zd", fmt.Sprintf("Carried slot %d exchanged with bank slot %d.", slot, bank))
}
