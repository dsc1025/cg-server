package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"strconv"
	"strings"
)

func eventBit[T ~uint32 | ~int32](words []T, id, value int32) bool {
	if id < 0 || int(id) >= len(words)*32 || value < 0 || value > 1 {
		return false
	}
	mask := T(1) << (id % 32)
	words[id/32] = words[id/32]&^mask | T(value)<<(id%32)
	return true
}

func (r *eventRun) assign(line string) bool {
	name, text, found := strings.Cut(line, "=")
	if !found {
		return false
	}
	a := &r.v.login.State
	for _, prefix := range []string{"globalflag", "gaglobalflag", "tglobalflag", "localflag", "localcount", "endevent", "nowevent"} {
		suffix, ok := strings.CutPrefix(name, prefix)
		if !ok {
			continue
		}
		op := byte('=')
		if prefix == "localcount" && (strings.HasSuffix(suffix, "+") || strings.HasSuffix(suffix, "-")) {
			op = suffix[len(suffix)-1]
			suffix = suffix[:len(suffix)-1]
		}
		id, valid := eventInt(suffix)
		if !valid || id < 0 {
			return false
		}
		value, valid := eventInt(text)
		if prefix == "localcount" {
			if id > 32 {
				return false
			}
			if !valid {
				value, valid = r.value(text)
			}
			if !valid {
				return false
			}
			counter := &r.v.vars.counts[id]
			if op == '+' {
				value += *counter
			} else if op == '-' {
				value = *counter - value
			}
			if id < 32 {
				value = int32(int8(value))
			}
			*counter = value
			return true
		}
		if !valid {
			return false
		}
		switch prefix {
		case "globalflag":
			return eventBit(a.GlobalFlags[:], id, value)
		case "gaglobalflag":
			for _, member := range r.partyIDs(r.p, r.v) {
				if v := r.saves.players[member]; v == nil || !eventBit(v.login.State.GlobalFlags[:], id, value) {
					return false
				}
			}
			return true
		case "tglobalflag":
			return eventBit(r.v.vars.temporary[:], id, value)
		case "localflag":
			return id <= 256 && eventBit(r.v.vars.flags[:], id, value)
		case "endevent":
			return eventBit(a.EndEvents[:], id, value)
		case "nowevent":
			return eventBit(a.CurrentEvents[:], id, value)
		}
	}
	return false
}

func (r *eventRun) action(line string) bool {
	if arg, ok := strings.CutPrefix(line, "encount"); ok {
		return r.encounter(arg, 2)
	}
	a := &r.v.login.State
	for _, kind := range []string{"player", "item", "pet"} {
		if arg, ok := strings.CutPrefix(line, "set"+kind); ok {
			return r.setField(kind, arg)
		}
	}
	switch {
	case strings.HasPrefix(line, "setlp"), strings.HasPrefix(line, "setfp"):
		points, index, mask := &a.HP, 0, int32(2)
		if line[3] == 'f' {
			points, index, mask = &a.ForcePoint, 1, 8
		}
		value, ok := eventInt(line[5:])
		if !ok {
			return false
		}
		if line[5] == '+' || line[5] == '-' {
			value += *points
		}
		*points = min(r.v.login.Status.Values[index], max(1, value))
		r.out.WriteString(maskedNumbers("aPc", mask, *points))
		return true
	case strings.HasPrefix(line, "setlevel"), strings.HasPrefix(line, "setcharm"):
		value, ok := eventInt(line[8:])
		if !ok {
			return false
		}
		field, mask := &a.Level, int32(0x8000)
		if line[3] == 'c' {
			field, mask = &a.Charm, 0x200000
		}
		if line[8] == '+' || line[8] == '-' {
			value += *field
			if field == &a.Level {
				value = max(1, value)
			}
		}
		if field == &a.Charm {
			value = min(100, max(0, value))
		}
		*field = value
		if r.v.login.Recalculate(r.cfg.data, r.cfg.primary) != nil {
			return false
		}
		r.out.WriteString(maskedNumbers("aPc", mask, value))
		return true
	case strings.HasPrefix(line, "playse"), strings.HasPrefix(line, "play_se"), strings.HasPrefix(line, "changepal"):
		var f [3]int32
		op, text, count := "murD", strings.TrimPrefix(strings.TrimPrefix(line, "play_se"), "playse"), 3
		if line[0] == 'c' {
			op, text, count, f[1] = "bJg", line[9:], 2, 1
		}
		parts := strings.Split(text, ",")
		if len(parts) != count && !(count == 2 && len(parts) == 1) {
			return false
		}
		for i, part := range parts {
			value, ok := eventInt(part)
			if !ok {
				return false
			}
			f[i] = value
		}
		r.out.WriteString(Numbers(op, f[:count]...))
		return true
	case strings.HasPrefix(line, "setaction"):
		value, ok := eventInt(line[9:])
		if !ok || uint32(value) >= 20 {
			return false
		}
		r.npcMotion(value)
		return true
	case strings.HasPrefix(line, "metamo"):
		value, ok := eventInt(line[6:])
		if !ok {
			return false
		}
		r.n.State.BaseImageNumber, r.n.State.BaseBaseImageNumber = value, value
		o, ok := r.world.Objects.Get(r.n.Object)
		if ok {
			r.npcChange(game.NPCChange{Object: r.n.Object, Cell: o.Cell(), Remove: value == 0, Show: value != 0})
		}
		return ok
	case strings.HasPrefix(line, "shipchartake"), strings.HasPrefix(line, "shipchardown"):
		ship, allowed, ok := r.shipValue(line)
		if !ok || allowed == 0 {
			return false
		}
		f := r.cfg.data.Travel.Ships[ship.ID].Fields
		if strings.HasPrefix(line, "shipchardown") {
			harbor := r.cfg.data.Travel.Harbors[ship.Harbor]
			copy(f[1:5], harbor.Fields[1:5])
		}
		return r.warpParty(r.p, point(game.Cell{Map: f[1], Floor: f[2], X: f[3], Y: f[4]}), r.now)
	case strings.HasPrefix(line, "giverecipe"):
		id, ok := eventInt(line[10:])
		if !ok || uint32(id) >= 2048 {
			return false
		}
		if knowsRecipe(a, id) {
			return true
		}
		d := r.cfg.data
		index, found := d.Crafting.RecipeIndex[id]
		if !found {
			return false
		}
		a.Recipes[id>>5] |= 1 << (id & 31)
		skills, err := EntrySkills(&r.v.login, d)
		r.out.WriteString(skills + textPacket("Zd", strings.Replace(r.cfg.messages[1218], "%s", d.Crafting.Recipes[index].Name, 1)))
		return err == nil
	case strings.HasPrefix(line, "give"), strings.HasPrefix(line, "kill"):
		return r.reward(line)
	case strings.HasPrefix(line, "setloginpoint"):
		value, ok := eventInt(line[13:])
		if ok {
			a.LoginPoint = value
		}
		return ok
	case strings.HasPrefix(line, "warp"):
		fields := strings.Split(line[4:], ",")
		if len(fields)%4 != 0 || len(fields) > 64 {
			return false
		}
		cells := make([]game.Cell, 0, len(fields)/4)
		for len(fields) != 0 {
			var dest [4]int32
			for i := range dest {
				v, ok := eventInt(fields[i])
				if !ok || v < 0 {
					return false
				}
				dest[i] = v
			}
			cells = append(cells, game.Cell{Map: dest[0], Floor: dest[1], X: dest[2], Y: dest[3]})
			fields = fields[4:]
		}
		i := 0
		if len(cells) > 1 {
			if r.itemRoll == nil {
				return false
			}
			i = r.itemRoll(0, len(cells)-1)
		}
		return i >= 0 && i < len(cells) && r.warpParty(r.p, point(cells[i]), r.now)
	case strings.HasPrefix(line, "globaltimer"):
		if len(line) < 12 || line[11] != 'a' && line[11] != 'b' {
			return false
		}
		text := strings.TrimPrefix(line[12:], "=")
		seconds, rest, ok := eventNumber(text)
		r.n.Origins[line[11]-'a'] = uint32(r.now.Unix()) - uint32(seconds)
		return ok && rest == "" || text == "" || text == "+" || text == "-"
	case strings.HasPrefix(line, "sethouselimit"):
		return r.world.SetHouseLimit(a, r.now.Unix(), line[13:])
	case strings.HasPrefix(line, "sethouse"):
		room, duration, found := strings.Cut(line[8:], ",")
		id, ok := eventInt(room)
		days, valid := eventInt(duration)
		expires := r.now.Unix() + int64(days)*86400
		if !found || !ok || !valid || days <= 0 || expires < 0 || expires > 2147483647 || r.v.presence == nil {
			return false
		}
		return r.world.SetGMRoom(r.v.presence, &r.v.login, id, int32(expires), r.cfg.messages)
	case strings.HasPrefix(line, "setvisitor"):
		value, ok := eventInt(line[10:])
		if !ok {
			return false
		}
		if line[10] == '+' || line[10] == '-' {
			value += r.n.State.ForcePoint
		}
		r.n.State.ForcePoint = max(0, value)
		return value >= 0
	case strings.HasPrefix(line, "addgold"):
		arg, level := strings.CutPrefix(line[7:], "level")
		amount, tail, ok := eventNumber(arg)
		if !ok {
			return false
		}
		notice := int32(-1)
		if tail != "" {
			if !strings.HasPrefix(tail, ",(") || !strings.HasSuffix(tail, ")") {
				return false
			}
			notice, ok = eventInt(tail[2 : len(tail)-1])
			if !ok {
				return false
			}
		}
		if level {
			amount *= a.Level
		}
		gold := a.Gold + amount
		if gold < 0 || gold > r.goldLimit() {
			return false
		}
		a.Gold = gold
		r.out.WriteString(maskedNumbers("aPc", 0x08000000, gold))
		msg := r.cfg.messages[1210]
		if amount < 0 {
			msg = r.cfg.messages[1211]
			amount = -amount
		}
		if notice != -1 {
			msg, ok = r.cfg.data.Messages[notice]
			if !ok {
				return false
			}
		}
		if msg != "" {
			r.out.WriteString(textPacket("Zd", strings.Replace(msg, "%d", strconv.Itoa(int(amount)), 1)))
		}
		return true
	case strings.HasPrefix(line, "message"), strings.HasPrefix(line, "systemmessage"):
		msg, tail, ok := r.message(strings.TrimPrefix(strings.TrimPrefix(line, "system"), "message"))
		if !ok || tail != "" {
			return false
		}
		text, ok := r.expand(msg, false)
		if !ok {
			return false
		}
		if line[0] == 's' {
			r.out.WriteString(textPacket("Zd", text))
		} else {
			r.out.WriteString(chatPacket(int32(r.n.Object.Number()), "P|"+prepared(r.n.State.Name+": "+text, 255), 0, 0))
		}
		return true
	}
	return r.assign(line)
}
