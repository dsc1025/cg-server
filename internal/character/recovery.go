package character

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
)

type Recovery struct {
	Values [7]int32
	Mask   uint32
}

func (item *Item) ArgumentValid() bool {
	return len(item.Text[3]) < 32 && strings.IndexByte(item.Text[3], 0) < 0
}

func (item *Item) RecoveryMode() int {
	if !item.ArgumentValid() {
		return -1
	}
	text := item.Text[3]
	switch {
	case strings.Contains(text, "LP"):
		return 1
	case !strings.Contains(text, "FP") && strings.Contains(text, "CM"):
		return 0
	case strings.Contains(text, "FP"), strings.Contains(text, "LO"), strings.Contains(text, "IJ"), strings.Contains(text, "SS"):
		return 2
	}
	return -1
}

func (item *Item) RecoveryValues(pet *Pet, key string, roll resource.Random) (Recovery, int32) {
	var r Recovery
	text := item.Text[3]
	if !item.ArgumentValid() {
		return r, -1
	}
	minimum := int32(-1)
	if _, rest, ok := strings.Cut(text, "RR"); ok {
		if n, _ := fmt.Sscanf(rest, "%d", &minimum); n == 1 {
			minimum = max(0, minimum)
		}
	}
	for i, tag := range [...]string{"LP", "FP", "CM", "LO", "IJ", "", "SS"} {
		if tag == "" || i == 2 && pet != nil || i == 3 && (pet == nil || pet.Text[2] != key && pet.Text[3] != key) {
			continue
		}
		_, rest, ok := strings.Cut(text, tag)
		if !ok {
			continue
		}
		var base int32
		n, _ := fmt.Sscanf(rest, "%d", &base)
		r.Mask |= 1 << i
		switch i {
		case 4:
			r.Values[i] = base * 25
		case 6:
			if pet != nil {
				return Recovery{}, 1355
			}
			r.Values[i] = base
		default:
			value := int32(1)
			if n == 1 {
				if roll == nil {
					return Recovery{}, -1
				}
				lower := base
				if i == 0 && minimum >= 0 {
					lower = minimum
				}
				value = int32(roll(int(trunc(float64(lower)*0.9)), int(trunc(float64(base)*1.1))))
			}
			if i == 3 {
				value *= 100
			}
			r.Values[i] = value
		}
	}
	return r, 0
}

func (l *Login) ApplyRecovery(pet *Pet, r Recovery) ([7]int32, int32) {
	var actual [7]int32
	a := &l.State
	hp, fp, injury, status := &a.HP, &a.ForcePoint, &a.Injury, &l.Status
	if pet != nil {
		if r.Mask&0x44 != 0 || pet.Fields[0] != 3 {
			return actual, -1
		}
		hp, fp, injury, status = &pet.Fields[9], &pet.Fields[10], &pet.Fields[38], &pet.Status
	}
	for i, current := range [...]*int32{hp, fp} {
		if r.Mask&(1<<i) != 0 {
			next := max(1, min(*current+r.Values[i], status.Values[i]))
			actual[i], *current = next-*current, next
		}
	}
	if r.Mask&4 != 0 {
		next := max(0, min(100, a.Charm+r.Values[2]))
		actual[2], a.Charm = next-a.Charm, next
	}
	if r.Mask&8 != 0 && pet != nil {
		old := pet.Fields[51]
		pet.Fields[51] = max(-10000, min(10000, old+r.Values[3]))
		actual[3] = trunc(float64(pet.Fields[51]-old) * 0.01)
	}
	if r.Mask&16 != 0 {
		if *injury >= 100 && r.Values[4] < 0 {
			return actual, 1356
		}
		if *injury <= 0 && r.Values[4] > 0 {
			return actual, 1357
		}
		next := max(0, min(100, *injury-r.Values[4]))
		actual[4], *injury = -((next - *injury) / 25), next
	}
	if r.Mask&64 != 0 {
		if a.Penalty == 0 && r.Values[6] > 0 {
			return actual, 1358
		}
		next := max(0, min(5, a.Penalty-r.Values[6]))
		actual[6], a.Penalty = a.Penalty-next, next
	}
	return actual, 0
}

func (l *Login) ConsumeItem(slot int) {
	item := l.Items[slot]
	if item.Fields[9] <= 1 {
		l.Items[slot] = nil
	} else {
		item.Fields[9]--
	}
}
