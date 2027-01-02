"""Reserved words and protected identifiers for the English conversion."""

C_KEYWORDS = set("""int char long short float double void unsigned signed const static extern struct enum
union typedef sizeof return if else while do switch case break default goto continue auto register volatile
inline restrict bool true false null""".split())

LIBC_RESERVED = set("""index close read write link remove open creat select poll socket accept bind listen
connect send recv fork exec exit abort malloc calloc realloc free printf scanf strlen strcmp strcpy memcpy
memset time clock clock_t div abs rand qsort bsearch signal raise sleep usleep nanosleep times getchar putchar
fgets fputs fopen fclose fread fwrite fseek ftell fflush stat fstat lstat access mkdir rmdir unlink rename
chmod chown utime getenv setenv putenv system perror strerror assert isalpha isdigit isspace toupper tolower
""".split())
PROTECT = C_KEYWORDS | LIBC_RESERVED | set("""main stdio stdlib unistd wchar string strings import include select poll socket
sys host index package profile engine logo plot read write open close start stop begin end run exec call send
recv reply answer request response query create destroy make build free alloc ptr arr list map node item info
data type kind mode state status flag bit byte word block sector cluster partition disk drive volume mount
point address addr port conn session client server peer user group owner perm right role key cert sign verify
hash check test probe sample input output source target dest src dst ref handle fd desc event msg message
packet header payload body content length width height depth radius angle scale zoom pan scroll drag drop
click tap touch gesture finger palm focus blur active enabled disabled visible hidden locked unlocked secure
safe vault store shop app program process thread task job worker queue stack heap pool cache buffer stream
pipe channel bridge relay proxy broker supervisor manager controller driver device hardware firmware software
kernel system core base common util helper tool script shell command cmd arg args argv argc env var param
option config setting preference account login logout password pass phrase token secret public private shared
global local atomic sync async lock unlock mutex spin semaphore wait signal notify wake sleep idle busy ready
done pending complete finish abort cancel retry good bad valid invalid correct wrong fail success pass skip
ignore allow deny grant revoke enable disable show hide draw render paint fill stroke clip crop resize rotate
flip mirror blend alpha beta gamma delta version release compile link load save restore backup recover rescue
reset reboot shutdown power battery energy charge level percent ratio rate speed freq frequency clock timer
delay timeout interval period network net wifi wireless bluetooth radio antenna strength bars fan temp
temperature thermal stick cd dvd iso squashfs microcode cpu gpu card family model vendor id serial number uuid
guid mac dns ntp tls ssl icmp arp route gateway subnet mask prefix hop ttl mss window glyph code point unicode
utf ascii latin polish english text str song album artist playlist library equalizer eq bass treble balance
mute note todo calendar alarm stopwatch world calc math digit decimal fraction operator operand result files
folders trash bin recycle copy move paste cut select all none invert preview viewer photo gallery thumbnail
catalog detail install uninstall update upgrade download settings appearance wallpaper theme light dark
language time sound storage about resources memory usage monitor welcome installer format erase delete confirm
back next finish browser general bank private tab bookmark history cookie cache notification alert toast badge
pill popup dialog modal suspend hibernate resume curtain keyboard mouse touchpad pointer cursor button
resolution refresh dpi ipc rpc api abi rect size internal date now placement listing readout directory
echo cd printf local export set shift done then fi esac for elif in function source exit trap eval unset
readonly declare typeset let getopts kill cat ls cp mv rm mkdir rmdir ln sed awk grep find sort uniq head tail
wc tr cut dd tar gzip xz gcc clang python3 git make amd intel arm x86 pci usb sata nvme acpi irq dma mmio i2c
spi uart gpio pwm rtc snd gui cli ui ux hover fuzz corpus seed tmp val buf len num cnt idx pos off max min sum
avg put add del rem cmp diff prev first last top bottom left right up down high low big small fast slow
stb_vorbis dr_flac dr_mp3 dr_wav wuffs monocypher fortify mesa ffmpeg musl amdgpu i915 crocus iris virtio virtq
vsock wayland dmabuf drm kms edid rfkill mac80211 hwsim libnotify libva radeonsi gsettings gschema pulse avdtp
a2dp avrcp sbc eapol dhcp sntp socks http https udp tcp ip eth wlan rfcomm hid uhid hogp eir sdp mgmt att gatt
l2cap hci le mtu crc sha aes gpt mbr fat exfat ntfs png jpeg jpg gif webp bmp ppm flac mp3 wav ogg h264 vp9 av1
aac va egl gl gbm xdg gtk glib dbus udev uevent c1 clan os init""".split())

