package resource

import (
	"strconv"
	"strings"
)

type Messages map[int32]string

func parseMessages(raw string, bad bool) Messages {
	out := Messages{}
	rows(raw, 2048, func(f []string) {
		if len(f) < 2 {
			return
		}
		v := strings.TrimSpace(f[0])
		i := 0
		if len(v) > 0 && (v[0] == '+' || v[0] == '-') {
			i++
		}
		for i < len(v) && v[i] >= '0' && v[i] <= '9' {
			i++
		}
		n, _ := strconv.ParseInt(v[:i], 10, 64)
		if n >= 1<<31-1 || n < 0 || n == 0 && !bad {
			return
		}
		out[int32(n)] = f[1]
	})
	return out
}
func (d *Data) BadLine(id int32, index, capacity int) (string, bool) {
	if id < 0 || index < 0 || capacity < 1 {
		return "", false
	}
	s := d.BadMessages[id]
	for range index {
		_, rest, ok := strings.Cut(s, "\\n")
		if !ok {
			return "", false
		}
		s = rest
	}
	line, _, _ := strings.Cut(s, "\\n")
	if len(line) >= capacity {
		return "", false
	}
	return line, true
}
