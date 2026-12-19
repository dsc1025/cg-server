package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"strconv"
	"strings"
)

type eventVariables struct {
	counts    [33]int32
	flags     [9]uint32
	temporary [8]uint32
}

func eventInt(text string) (int32, bool) {
	n, err := strconv.ParseInt(text, 10, 32)
	return int32(n), err == nil
}

func eventCompare(actual int32, op string, expected int32) (bool, bool) {
	switch op {
	case "==":
		return actual == expected, true
	case "!=":
		return actual != expected, true
	case "<":
		return actual < expected, true
	case "<=":
		return actual <= expected, true
	case ">":
		return actual > expected, true
	case ">=":
		return actual >= expected, true
	}
	return false, false
}

func (r *eventRun) condition(text string, arithmetic bool) (bool, bool) {
	if text == "" {
		return true, true
	}
	all := true
	for {
		end := strings.IndexAny(text, "&|")
		part := text
		if end >= 0 {
			if end+1 >= len(text) || text[end] != text[end+1] {
				return false, false
			}
			part = text[:end]
		}
		if part == "" {
			return false, false
		}
		if all {
			var ok bool
			all, ok = r.test(part, arithmetic)
			if !ok {
				return false, false
			}
		}
		if end < 0 {
			return all, true
		}
		if text[end] == '|' {
			if all {
				return true, true
			}
			all = true
		}
		text = text[end+2:]
	}
}

func (r *eventRun) test(text string, arithmetic bool) (bool, bool) {
	for _, kind := range []string{"player", "pet", "item"} {
		if arg, found := strings.CutPrefix(text, "get"+kind); found {
			i := strings.IndexAny(arg, ",=+-*/!<>")
			if i < 1 {
				return false, true
			}
			value, valid := fieldNumber(r.field(kind, arg[:i]))
			if !valid {
				return false, true
			}
			cmp := strings.TrimPrefix(arg[i:], ",")
			end := 1
			if len(cmp) > 1 && cmp[1] == '=' {
				end++
			}
			if len(cmp) <= end {
				return false, true
			}
			expected, ok := eventInt(cmp[end:])
			pass, _ := eventCompare(value, cmp[:end], expected)
			return ok && pass, true
		}
	}
	i := strings.IndexAny(text, "=!<>")
	if i < 1 {
		return false, false
	}
	j := i + 1
	if j < len(text) && text[j] == '=' {
		j++
	}
	left, op, right := text[:i], text[i:j], text[j:]
	if left == "strcmpchat" || left == "strstrchat" {
		match := r.chat == ""
		if right != "r" {
			id, ok := eventInt(right)
			msg, exists := r.cfg.data.Messages[id]
			if !ok || !exists {
				return false, false
			}
			match = msg == r.chat || left == "strstrchat" && strings.Contains(msg, r.chat)
		}
		return match != (op == "!="), op == "==" || op == "!="
	}
	expected, ok := eventInt(right)
	if !ok {
		expected, ok = r.characterValue(right)
	}
	if !ok {
		return false, false
	}
	if left == "haveitem" || left == "equipitem" || left == "haveleak0item" || left == "haveleak1item" {
		found := false
		for slot, item := range r.v.login.Items {
			if item == nil || item.Fields[0] != expected || left == "equipitem" && slot >= 8 ||
				left == "haveleak0item" && item.Fields[63] == 1 || left == "haveleak1item" && item.Fields[63] == 0 {
				continue
			}
			found = true
		}
		return found != (op == "!="), op == "==" || op == "!="
	}
	var actual int32
	sign := int32(1)
	for {
		stop := len(left)
		if arithmetic {
			for k := 1; k < len(left); k++ {
				if (left[k] == '+' || left[k] == '-') && left[k-1] != ',' && left[k-1] != '_' {
					stop = k
					break
				}
			}
		}
		value, valid := r.value(left[:stop])
		if !valid {
			return false, false
		}
		actual += sign * value
		if stop == len(left) {
			break
		}
		sign = 1
		if left[stop] == '-' {
			sign = -1
		}
		left = left[stop+1:]
	}
	return eventCompare(actual, op, expected)
}

func (r *eventRun) characterValue(key string) (int32, bool) {
	a := &r.v.login.State
	switch key {
	case "floor":
		return a.Floor, true
	case "xpos":
		return a.X, true
	case "ypos":
		return a.Y, true
	case "level":
		return a.Level, true
	case "lp":
		return a.HP, true
	case "fp":
		return a.ForcePoint, true
	case "gold":
		return a.Gold, true
	case "fame":
		return a.Fame, true
	case "bbimage":
		return a.BaseBaseImageNumber, true
	case "bimage":
		return a.BaseImageNumber, true
	case "imagetype":
		return a.ImageType, true
	case "jobancestry":
		return a.JobAncestry, true
	case "jobrank":
		return a.JobRank, true
	case "job":
		return a.MainJob, true
	case "charm":
		return a.Charm, true
	case "luck":
		return a.Luck, true
	case "houseid":
		return a.HouseID, true
	case "trueimage":
		return a.OriginalImageNumber, true
	case "maxlp":
		return r.v.login.Status.Values[0], true
	case "maxfp":
		return r.v.login.Status.Values[1], true
	case "trialflg":
		return r.v.trial, true
	}
	return 0, false
}

func (r *eventRun) value(key string) (int32, bool) {
	if strings.HasPrefix(key, "ship") {
		_, value, ok := r.shipValue(key)
		return value, ok
	}
	if text, found := strings.CutPrefix(key, "recipeflg"); found {
		id, ok := eventInt(strings.TrimPrefix(text, "_"))
		if knowsRecipe(&r.v.login.State, id) && ok {
			return 1, true
		}
		return 0, ok
	}
	if v, ok := r.characterValue(key); ok {
		return v, true
	}
	l := &r.v.login
	a := &l.State
	switch key {
	case "group":
		return int32(len(r.partyIDs(r.p, r.v))), true
	case "itemspace":
		var free int32
		for i := 8; i < min(len(l.Items), int(a.ItemLimit)); i++ {
			if l.Items[i] == nil {
				free++
			}
		}
		return free, true
	case "petspace":
		return int32(5 - len(l.Pets)), true
	case "checkskillslot":
		return a.HaveSkillLimit, true
	case "nowtime":
		return game.NPCPhase(uint32(r.now.Unix())), true
	case "visitor":
		return r.n.State.ForcePoint, true
	case "globaltimera", "globaltimerb":
		return int32(uint32(r.now.Unix()) - r.n.Origins[key[11]-'a']), true
	case "houselimit":
		return a.HouseLimit - int32(r.now.Unix()), true
	case "sex":
		image := uint32(a.BaseBaseImageNumber)
		if image-100000 < 174 || image-105000 < 174 || image-106000 < 174 {
			return 1, true
		}
		return 0, true
	case "albumitemflg", "getalbumflgtotal":
		return 0, true
	}
	if arg, ok := strings.CutPrefix(key, "random"); ok {
		x, y, found := strings.Cut(arg, ",")
		upper, u := eventInt(x)
		mode, m := eventInt(y)
		if !found || !u || !m {
			return 0, false
		}
		v := int32(1)
		if upper != 1 {
			if r.itemRoll == nil {
				return 0, false
			}
			lo, hi := min(1, upper), max(1, upper)
			v = int32(r.itemRoll(int(lo), int(hi)))
			if v < lo || v > hi {
				return 0, false
			}
		}
		switch mode {
		case 0:
		case 1:
			v = v/2*2 + 1
			if v > upper {
				v -= 2
			}
		case 2:
			v = v / 2 * 2
			if v <= 0 {
				v += 2
			}
		default:
			v = 1
		}
		return v, true
	}
	for _, prefix := range []string{"localcount", "localflag", "globalflag", "tglobalflag", "endevent", "nowevent", "bankitem", "hitem", "item", "leak0item", "leak1item", "stampcount"} {
		arg, found := strings.CutPrefix(key, prefix)
		if !found {
			continue
		}
		id, ok := eventInt(strings.TrimPrefix(arg, "_"))
		if !ok || id < 0 {
			return 0, false
		}
		word, bit := id/32, id%32
		var flags uint32
		switch prefix {
		case "localcount":
			if id > 32 {
				return 0, false
			}
			return r.v.vars.counts[id], true
		case "localflag":
			if id > 256 {
				return 0, false
			}
			flags = r.v.vars.flags[word]
		case "globalflag":
			if id >= 512 {
				return 0, id == 512
			}
			flags = a.GlobalFlags[word]
		case "tglobalflag":
			if id >= 256 {
				return 0, false
			}
			flags = r.v.vars.temporary[word]
		case "endevent", "nowevent":
			if id >= 1024 {
				return 0, false
			}
			flags = uint32(a.EndEvents[word])
			if prefix == "nowevent" {
				flags = uint32(a.CurrentEvents[word])
			}
		case "bankitem":
			var count int32
			for slot, item := range l.Bank {
				if slot < int(a.MaxPoolItemHaveLimit) && item != nil && item.Fields[0] == id {
					count++
				}
			}
			return count, true
		default:
			var count int32
			for slot, item := range l.Items {
				if item == nil || item.Fields[0] != id || prefix == "hitem" && slot < 8 ||
					prefix == "leak0item" && item.Fields[63] == 1 || prefix == "leak1item" && item.Fields[63] == 0 {
					continue
				}
				if prefix == "stampcount" {
					return item.Fields[71], true
				}
				count += item.Fields[9]
			}
			return count, true
		}
		return int32(flags >> bit & 1), true
	}
	return 0, false
}
