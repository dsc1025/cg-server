package config

import (
	"errors"
	"fmt"
	"strconv"
	"strings"
)

type Options struct {
	Setup, Export string
	Debug         uint8
	Usage, Dump   bool
}

func limited(s string, capacity int) string {
	if len(s) < capacity {
		return s
	}
	i := 0
	for i < len(s) {
		n := 1
		if s[i] >= 128 && i+1 < len(s) {
			n++
		}
		if i+n >= capacity {
			break
		}
		i += n
	}
	return s[:i]
}
func Parse(args []string) (Options, error) {
	o := Options{Setup: "setup.cf"}
	for len(args) > 0 {
		a := args[0]
		args = args[1:]
		if len(a) < 2 || a[0] != '-' || a == "--" {
			break
		}
		if !strings.ContainsRune("dfe", rune(a[1])) || len(a) == 2 && len(args) == 0 {
			o.Usage = true
			break
		}
		v := a[2:]
		if v == "" {
			v = args[0]
			args = args[1:]
		}
		switch a[1] {
		case 'f':
			o.Setup = limited(v, 32)
		case 'e':
			o.Dump = true
			o.Export = v
			return o, nil
		case 'd':
			if v == "" {
				o.Debug = 0
				continue
			}
			n, err := strconv.ParseInt(strings.TrimLeft(v, " \t\r\n\v\f"), 10, 32)
			if err != nil && !errors.Is(err, strconv.ErrRange) {
				return o, fmt.Errorf("Specify digit number")
			}
			o.Debug = uint8(n)
		}
	}
	return o, nil
}
