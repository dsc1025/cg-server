package app

import (
	"fmt"
	"strings"
	"unicode/utf8"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func rewardFragment(raw string, limit int) string {
	if len(raw) <= limit {
		return raw
	}
	for limit > 0 && !utf8.RuneStart(raw[limit]) {
		limit--
	}
	return raw[:limit]
}

func rewardPacket(report game.BattleReward) string {
	var out, items strings.Builder
	record := func(slot int, g game.BattleRewardGrowth) {
		flag := 0
		if g.Levels > 0 {
			flag = 1
		}
		if slot < 0 || g.Experience >= 0 {
			fmt.Fprintf(&out, "%d|%d|%s", slot, flag, protocol.Number(g.Experience))
		}
		out.WriteByte(',')
	}
	record(-2, report.Player)
	n := 0
	for i, pet := range report.Pets {
		if pet.Processed && n < 3 {
			record(i, pet)
			n++
		}
	}
	out.WriteString(strings.Repeat(",", 3-n))
	appendItem := func(fragment string) { items.WriteString(rewardFragment(fragment, 511-items.Len())) }
	for _, item := range report.Items {
		if item.Slot >= 8 {
			appendItem(prepared(fmt.Sprintf("%d|%s", item.Image, prepared(item.Name, 255)), 255))
		}
		appendItem("|")
	}
	out.WriteString(items.String())
	out.WriteByte(',')
	for i, delta := range report.Skills {
		if delta > 0 {
			fmt.Fprintf(&out, "%X|%s", report.SkillLevels>>i&1, protocol.Number(delta))
		}
		out.WriteByte(',')
	}
	return textPacket("Gn", rewardFragment(out.String(), 1023))
}

func (s *server) deliverBattleReward(p *link, v *player, report game.BattleReward, now int32) {
	l, d := &v.login, s.cfg.data
	v.battleLevelUp = v.battleLevelUp || report.Player.Levels > 0
	for i, g := range report.Pets {
		if g.Levels > 0 {
			v.battlePetLevels[i] = l.Pets[i]
		}
	}
	state := &l.State
	maximum := max(1, int(s.cfg.primary.Integer("maxlevel", 130)))
	view := inventoryView{s.cfg, l, now}
	send := func(text string) {
		if text != "" {
			s.sendSelection(p, []byte(text))
		}
	}
	debug := func(name string, level int32, g game.BattleRewardGrowth) {
		if state.DataFlags1&2 == 0 || s.cfg.setup.Numbers["battledebugmsg"] == 0 {
			return
		}
		if g.Experience > 0 {
			send(textPacket("Zd", fmt.Sprintf(s.cfg.messages[654], name, g.Experience)))
		}
		if g.Levels > 0 {
			send(textPacket("Zd", fmt.Sprintf(s.cfg.messages[655], name, level)))
		}
	}
	debug(state.Name, state.Level, report.Player)
	if report.Player.Levels == 0 {
		send(maskedNumbers("aPc", 0x2000, state.Exp))
	} else {
		next, _ := d.Progression.Experience(false, int(state.Level)+1, maximum)
		send(Numbers("kg", state.LevelUpPoint) + maskedNumbers("aPc", 0xe000, state.Exp, next, state.Level) + maskedNumbers("UU", 0x800, state.DuelPoint))
		s.partyAppearance(p, v)
		for i, skill := range l.Skills {
			if skill.ID != -1 {
				if text, err := skillRange(l, d.Skills, i, i+1); err == nil {
					send(text)
				}
			}
		}
		slots := []int{0, 1, 2, 3, 4, 5, 7, 0}
		for i := 8; i < 28; i++ {
			slots = append(slots, v.inventoryPage*20+i)
		}
		send(view.slots(v.inventoryPage, slots...))
	}
	for i, g := range report.Pets {
		pet := l.Pets[i]
		if pet == nil {
			continue
		}
		if g.Processed {
			name := pet.Text[1]
			if name == "" {
				name = pet.Text[0]
			}
			debug(name, pet.Fields[8], g)
			send(Numbers("sA", int32(i), pet.Fields[42]))
		}
		if !g.Processed || g.Levels > 0 {
			if text, err := petSummary(l, i, d, maximum); err == nil {
				send(text)
			}
			if g.Levels > 0 {
				send(petDetails(l, i))
			}
		}
	}
	send(rewardPacket(report))
	var slots []int
	for _, item := range report.Items {
		if item.Slot >= 8 {
			slots = append(slots, item.Slot)
		}
	}
	if len(slots) > 0 {
		send(view.slots(v.inventoryPage, slots...))
	}
}
