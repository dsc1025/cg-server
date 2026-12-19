package app

import "strings"

func (r *eventRun) compute(current int32, text string) (int32, bool) {
	limit := int32(-1)
	if strings.HasPrefix(text, ",") {
		var valid bool
		limit, text, valid = eventNumber(text[1:])
		if !valid {
			return 0, false
		}
	}
	if len(text) < 2 || !strings.ContainsRune("=+-*/", rune(text[0])) {
		return 0, false
	}
	op := text[0]
	text, eq := strings.CutPrefix(text[1:], "=")
	if op != '=' && !eq {
		return 0, false
	}
	v, ok := eventInt(text)
	if !ok {
		return 0, false
	}
	if limit == 0 {
		if v < 1 || r.itemRoll == nil {
			return 0, false
		}
		rolled := r.itemRoll(0, int(v)-1)
		if rolled < 0 || rolled >= int(v) {
			return 0, false
		}
		v = int32(rolled)
	}
	switch op {
	case '+':
		v = current + v
	case '-':
		v = current - v
	case '*':
		v = current * v
	case '/':
		if limit < 0 {
			current, v = v, current
		}
		if v == 0 {
			return 0, false
		}
		v = current / v
	}
	if limit > 0 {
		v = min(v, limit)
	}
	return v, true
}

func (r *eventRun) setField(kind, arg string) bool {
	i := strings.IndexAny(arg, ",=+-*/")
	if i < 1 {
		return false
	}
	ptr := r.field(kind, arg[:i])
	current, ok := fieldNumber(ptr)
	if !ok {
		return false
	}
	value, ok := r.compute(current, arg[i:])
	if !ok {
		return false
	}
	switch target := ptr.(type) {
	case *int32:
		*target = value
	case *int8:
		*target = int8(value)
	}
	l := &r.v.login
	d := r.cfg.data
	maximum := max(1, int(r.cfg.primary.Integer("maxlevel", 130)))
	if kind == "pet" {
		r.out.WriteString(Numbers("sA", 0, l.Pets[0].Fields[42]))
		l.RecalculatePet(0, d, r.cfg.primary)
		status, _ := petStatus(l, 0, d, maximum)
		r.out.WriteString(status)
	} else {
		if kind == "player" {
			r.out.WriteString(Numbers("kg", l.State.LevelUpPoint))
		} else if r.v.inventoryPage == 0 {
			r.out.WriteString((inventoryView{r.cfg, l, int32(r.now.Unix())}).slots(0, 8))
		}
		l.Recalculate(d, r.cfg.primary)
		if kind == "player" {
			job, _ := jobPacket(l, d)
			r.out.WriteString(job)
		}
		status, _ := CharacterStatus(l, d, maximum, false)
		r.out.WriteString(status)
		if kind == "player" {
			var b strings.Builder
			decimalFields(&b, l.State.Album[:30]...)
			r.out.WriteString(textPacket("Ilz 0", b.String()))
		}
	}
	if record, err := r.playerRecord(r.v); err == nil {
		r.nearbyPacket(r.p.recipient, nil, textPacket("nsY", record))
	}
	return true
}
