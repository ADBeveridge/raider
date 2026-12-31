# Raider

Raider is a file deletion program designed to permanently remove sensitive files from your computer, enhancing data privacy. It overwrites your files with random data and then obfuscates the filename before deleting the file itself. 

Symlinks are not followed.

## Caveats
There are three levels of media sanitization, in order of effectiveness:
 - Clear (the specific file/block)
 - Purge (the whole drive)
 - Destroy (the hardware) 

Raider only performs clear operations on files, and depending on your needs this is the appropriate sanitization level. 

However, modern SSDs use certain technologies to extend its lifetime, which has the side effect of ensuring that a file is never perfectly cleared, and no software can fix that. It still does significantly increase the difficulty of data recovery though, since it requires specialized software/hardware.

To read more on this topic see the NIST <a href="https://nvlpubs.nist.gov/nistpubs/SpecialPublications/NIST.SP.800-88r2.pdf">Guidelines for Media Sanitization</a>.

## Download


<a href='https://flathub.org/apps/details/com.github.ADBeveridge.Raider'><img alt="Flathub" src="https://img.shields.io/flathub/v/com.github.ADBeveridge.Raider?style=for-the-badge&logo=flathub"/></a>

<a href="https://archlinux.org/packages/extra/x86_64/raider/"><img alt="AUR" src="https://img.shields.io/archlinux/v/extra/x86_64/raider?style=for-the-badge&logo=archlinux"></a> 

<a href='https://copr.fedorainfracloud.org/coprs/infiniti151/flatpak-apps/'><img alt="COPR" src='https://img.shields.io/badge/COPR-V3.1.0-blue?style=for-the-badge&logo=fedora'></a>

## Useful Links

*   Compiling: <https://github.com/ADBeveridge/raider/blob/main/BUILD.md>
*   GNOME Circle: <https://apps.gnome.org/Raider>
*   Build manifest: <https://github.com/flathub/com.github.ADBeveridge.Raider>
*   Report issues: <https://github.com/ADBeveridge/raider/issues/>

