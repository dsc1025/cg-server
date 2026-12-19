package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) magicOption(actor *BattleActor, key string, value int32) (int32, bool) {
	tech := inputTech(t.data.Skills, actor.Commands[0].Tech)
	if tech == nil {
		return value, true
	}
	if _, raw, found := strings.Cut(tech.Text[2], key); found {
		fmt.Sscanf(raw, "%d", &value)
	}
	return t.skillOption(actor, t.data, tech, key, value)
}

func (t battleTargets) spellBase(actor *BattleActor) (int32, bool) {
	cmd := actor.Commands[0]
	if cmd.Action != 47 || uint32(cmd.Target) >= 21 {
		return t.magicOption(actor, "AR:", 0)
	}
	tech := inputTech(t.data.Skills, cmd.Tech)
	if tech == nil {
		return 0, false
	}
	lo, ok := t.strikeOption(actor, "D1:", 1)
	if !ok || !strings.Contains(tech.Text[2], "D2:") {
		return 0, ok
	}
	hi, ok := t.strikeOption(actor, "D2:", 1)
	if !ok {
		return 0, false
	}
	return t.draw(lo, hi)
}

func (t battleTargets) battleItemAction(pos int, rules BattleRules) bool {
	_, actor := t.actorAt(pos)
	if actor == nil || actor.Player == nil {
		return true
	}
	cmd := &actor.Commands[0]
	if cmd.Tech < 8 {
		return true
	}
	page := 0
	if t.notices.InventoryPage != nil {
		page = t.notices.InventoryPage(actor.Number)
	}
	slot := int(cmd.Tech) + page*20
	if page < 0 || slot < 8 || slot >= len(actor.Player.Items) {
		return true
	}
	item := actor.Player.Items[slot]
	if item == nil || item.Fields[63] == 0 {
		return true
	}
	if item.Text[7] == "ITEM_useBomb" || item.Text[7] == "IuBb" {
		return t.throwBomb(pos, slot, rules)
	}
	if cmd.Target < 20 && t.AtPosition(int(cmd.Target)) == nil {
		return true
	}
	switch item.Text[7] {
	case "ITEM_guildmon", "IuGM":
		if pos < 0 || pos >= 20 || actor.State < 2 || actor.Player.State.WhichType != 1 {
			return true
		}
		if t.notices.EquipmentChange == nil || t.guardians == nil {
			return false
		}
		entry := &t.guardians.entries[pos/10][pos%5]
		before, offset := entry.chances, len(t.Output)
		if !t.ChargeGuardian(pos) || !t.Output.Append(fmt.Sprintf("ITM|e7|r%X|", pos)) || actor.Player.Items[slot] != item || !t.notices.EquipmentChange(actor.Number, -1, slot) {
			entry.chances = before
			t.Output = t.Output[:offset]
			return false
		}
		return true
	case "ITEM_useSeal", "IuSl":
		return t.useSeal(pos, int(cmd.Target), slot, rules.capture)
	case "ITEM_useRecovery", "IuRc":
		return t.recoveryItem(pos, slot)
	case "ITEM_useMagicAttack", "IuMA":
		if t.notices.EquipmentChange == nil || !t.castMagic(pos, rules) || actor.Player.Items[slot] != item {
			return false
		}
		return t.notices.EquipmentChange(actor.Number, -1, slot)
	}
	return true
}

func (t battleTargets) castMagic(pos int, rules BattleRules) bool {
	e, actor := t.actorAt(pos)
	if actor == nil {
		return false
	}
	cmd := actor.Commands[0]
	missile := cmd.Action == 2509
	item := cmd.Action == 9
	var targets []int
	var base int32
	var ok bool
	if !missile && !item {
		if inputTech(t.data.Skills, cmd.Tech) == nil {
			return true
		}
		base, ok = t.spellBase(actor)
		if !ok {
			return false
		}
		charged, valid := t.chargeSkill(pos)
		if !valid || !charged {
			return valid
		}
	}
	if !missile {
		targets, ok = t.selectTargets(pos, int(cmd.Target), true)
		if !ok || len(targets) == 0 && !item {
			return ok
		}
	}
	var cost int32
	if item {
		cmd.Tech = 0x76c
		actor.Commands[0].Tech = cmd.Tech
	} else {
		cost, ok = t.skillCost(actor)
	}
	if !ok || !t.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|", uint32(cmd.Tech), uint32(cost), uint32(t.Animation), pos)) {
		return false
	}
	if !item && t.MagicFlags&16 != 0 && t.MagicDuration > 0 {
		v, _ := actor.view(t.data.Enemies)
		return t.blockedSpell(v.Name)
	}
	if missile {
		targets, ok = t.magic(pos, int(cmd.Target))
		if !ok || len(targets) == 0 {
			return ok
		}
	}
	if (cmd.Action == 46 || missile) && len(targets) > 0 {
		t.targetFame(actor, targets[0], 70, 5, false)
	}
	if len(targets) > 20 {
		return false
	}
	count := 0
	if !missile {
		for _, target := range targets {
			_, d := t.actorAt(target)
			if d != nil && d.TypeState != 2 && t.effectsEntry(target).Fields[63] > 0 {
				count++
			}
			if count == 2 {
				break
			}
		}
	}
	scale := e.secondaryFactor()
	var refs []magicReflection
	for _, target := range targets {
		if t.AtPosition(target) == nil {
			continue
		}
		var damage magicDamage
		if missile {
			damage, ok = t.missileDamage(pos, target, len(targets), rules)
		} else {
			damage, ok = t.magicAttackDamage(pos, target, base, scale, rules)
		}
		if !ok || !t.magicTarget(pos, target, damage, missile, count == 2, &refs) {
			return false
		}
	}
	if !t.replayMagic(pos, refs, missile) {
		return false
	}
	if missile && (actor.Player != nil || actor.Pet != nil) {
		if _, ok = t.paySkill(pos); !ok {
			return false
		}
	}
	return t.Output.Append("FF|")
}
