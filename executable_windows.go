package buildinfo

import "golang.org/x/sys/windows"

// executable is the image this process mapped. os.Executable returns the path it
// was launched by, so home-sync's current junction would hide the release, and
// resolving that junction later would name whatever release it has moved on to.
func executable() (string, error) {
	buffer := make([]uint16, windows.MAX_LONG_PATH)
	n := uint32(len(buffer))
	if err := windows.QueryFullProcessImageName(windows.CurrentProcess(), 0, &buffer[0], &n); err != nil {
		return "", err
	}
	return windows.UTF16ToString(buffer[:n]), nil
}
