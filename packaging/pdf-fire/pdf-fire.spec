# PDF Fire — Fedora package (binary repackaging).
#
# Not built from a tarball: scripts/make-rpm.sh compiles PDF Fire inside a Fedora container,
# against Fedora's own Qt and libraries, stages `cmake --install` under /opt/pdf-fire, and then
# runs rpmbuild on this spec in the same container with the stage passed in:
#
#   rpmbuild -bb pdf-fire.spec --define "pdffire_stage <dir>" --define "pdffire_version 0.1.17" \
#            --define "pdffire_engine 1.6.0.0" --define "pdffire_private_libs <regex>"
#
# Everything private lives in /opt/pdf-fire (the programs carry RPATH $ORIGIN/../lib), the same
# layout as the .deb from scripts/make-deb.sh, so nothing collides with a Fedora pdf4qt package.
# The package is left UNSIGNED on purpose — signing is a separate step.

%{!?pdffire_version: %global pdffire_version 0.1.17}
%{!?pdffire_engine: %global pdffire_engine 1.6.0.0}
%{!?pdffire_stage: %{error:pdffire_stage is not set - build with scripts/make-rpm.sh}}

# The stage is already stripped by make-rpm.sh; no debuginfo sub-packages
%global debug_package %{nil}
%global __strip /bin/true

# The private libraries in /opt/pdf-fire (the PDF4QT engine, its plugins, ONNX Runtime) are
# neither offered to the rest of the system nor required from it. Library dependencies on
# Fedora's own packages (Qt 6, OpenSSL, lcms2, tesseract, SANE ...) are still computed by rpm.
%global __provides_exclude_from ^/opt/pdf-fire/.*$
# (make-rpm.sh passes the exact sonames found in the stage; this default covers the same set)
%{!?pdffire_private_libs: %global pdffire_private_libs ^lib(Pdf4Qt[A-Za-z]*|onnxruntime[_a-z]*)[.]so.*$}
%global __requires_exclude %{pdffire_private_libs}

Name:           pdf-fire
Version:        %{pdffire_version}
Release:        1%{?dist}
Summary:        PDF editor - view, annotate, edit, sign, redact and protect PDF files

# PDF Fire and the PDF4QT engine are MIT. Bundled: ONNX Runtime (MIT), the Kokoro voice
# model (Apache-2.0), the misaki pronunciation data (Apache-2.0); the static Clipper2 (BSL-1.0),
# blend2d and asmjit (Zlib); the signature fonts in the resources (OFL-1.1, Apache-2.0);
# the QR Code generator of Project Nayuki (MIT).
# Their texts are in /usr/share/licenses/pdf-fire (src/3rdparty_licenses) and next to the
# voice data in /opt/pdf-fire/share/pdf-fire/voice.
License:        MIT AND Apache-2.0 AND BSL-1.0 AND Zlib AND OFL-1.1
URL:            https://github.com/JakubMelka/PDF4QT
ExclusiveArch:  x86_64

# ZapfDingbats clone (D050000L) and the rest of the base-35 fonts: without them form
# check boxes and the standard PDF fonts do not render
Requires:       urw-base35-fonts
Requires:       urw-base35-d050000l-fonts
Requires:       hicolor-icon-theme
Requires:       qt6-qtimageformats
# OCR (the OCR plugin links libtesseract; this adds the English data) and network scanners
Recommends:     tesseract
Recommends:     tesseract-langpack-eng
Recommends:     sane-airscan

%description
PDF Fire is a native PDF editor for Linux, built on the PDF4QT engine
(%{pdffire_engine}). Annotations, form filling, page content editing,
encryption and permissions, digital signatures, redaction, document compare,
page organising, OCR, scanning and natural-voice read aloud.

%prep
# nothing to unpack: the stage is a finished install tree

%build
# built by scripts/make-rpm.sh before rpmbuild runs

%install
cp -a %{pdffire_stage}/. %{buildroot}/

%post
# The update repository: added once, unless it is set up already (the commands of the
# download page) or the administrator said no (REPO_ADD=false in /etc/default/pdf-fire)
if [ -f /etc/default/pdf-fire ] && grep -qs '^REPO_ADD=false' /etc/default/pdf-fire; then
    :
elif grep -qs 'firehouse360.com/pdf-fire/rpm' /etc/yum.repos.d/*.repo; then
    :
else
    cat > /etc/yum.repos.d/pdf-fire.repo <<'REPO'
# Added by the pdf-fire package: PDF Fire updates arrive with the other updates.
# Removed again when pdf-fire is removed. To stop the package from adding it, put
# REPO_ADD=false into /etc/default/pdf-fire and delete this file.
[pdf-fire]
name=PDF Fire
baseurl=https://firehouse360.com/pdf-fire/rpm
enabled=1
gpgcheck=1
repo_gpgcheck=1
gpgkey=file:///etc/pki/rpm-gpg/RPM-GPG-KEY-pdf-fire
REPO
    chmod 644 /etc/yum.repos.d/pdf-fire.repo
fi
exit 0

%postun
# Removed (not upgraded): the repository, which the package added, goes too
if [ "$1" -eq 0 ] && grep -qs '^# Added by the pdf-fire package' /etc/yum.repos.d/pdf-fire.repo; then
    rm -f /etc/yum.repos.d/pdf-fire.repo
fi
exit 0

%files
%license %{_datadir}/licenses/%{name}
%{_sysconfdir}/pki/rpm-gpg/RPM-GPG-KEY-pdf-fire
/opt/pdf-fire
%{_bindir}/pdf-fire
%{_datadir}/applications/pdf-fire.desktop
%{_datadir}/metainfo/com.firehouse360.PDFFire.metainfo.xml
%{_datadir}/icons/hicolor/*/apps/pdf-fire.*

%changelog
* Sat Dec 26 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.17-1
- Fixed: JPEG pictures in PDFs made by Chrome could show wrong colors (teal and pink).
- Fixed: pictures with a one-bit transparency mask could be missing, and some PDFs compressed with
  Ghostscript opened with blank pages.
- Security: a JPEG picture that ends too early could overwrite memory. Damaged pictures, forms and
  gradients no longer crash the program or use up the memory.
- Fixed: a damaged file with saved changes could open in its old version; now the last one opens.
- Fixed: pages extracted from a document could still carry the form values, and with PageMaster and
  PdfTool the whole content, of the pages left out.
- Security: a tiny hostile file could end the program when it was opened (outlines, name trees,
  layers, forms). Several of these fixes follow the work of PDF4QT 2.0.
- Security: the question before a link opens always shows the plain address; only web, e-mail and
  phone links are opened.
* Sun Dec 06 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.16-1
- Fixed: some embedded fonts (for example PDFs printed from Chrome with variable fonts) showed white
  slivers and spikes inside the letters. Glyphs are now filled with the font's own (nonzero) rule.
- Fixed: encrypted PDFs with extra data after the end of the file (FEMA certificates carry the web
  page they were downloaded from) opened as a blank page.
* Sat Oct 31 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.15-1
- Right click on a page: rotate that page (saved) or the view, insert a blank page, a PDF or pictures
  after it, duplicate, extract or delete it, zoom, find, print and the document info - like Acrobat.
- TIFF files (scans and faxes, every page) open as a new PDF, which is not saved yet; Save suggests
  the same name with .pdf beside the TIFF. The TIFF itself is never changed.
- The image format plugins of Qt are now required (qt6-qtimageformats) - without them no TIFF
  could be read, not even by Create PDF from Pictures.
- Fixed: a damaged form (fields listing each other as kids) crashed PDF Fire; searching with a
  regular expression which matches empty text read past the end of the text.
* Tue Oct 20 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.14-1
- Edit Text: a new button next to Add Text - point at a line or paragraph, click, and type. While you
  type you see the document's own font in place (no white box); Esc cancels, Enter / Ctrl+Enter or a
  click outside applies, and a failed edit keeps what you typed.
- Better text encoding: characters the font lacks use a matching fallback font instead of a blank;
  Linux fonts (DejaVu, Liberation, Noto, Carlito) are tried first.
- Comments: notes show the author (your login name, changeable) and a threaded Comments panel.
- Pages: Organize Pages (drag, duplicate, reverse, extract, split), pictures to PDF, Insert PDF keeps
  bookmarks, page size.
- Fill & Sign: saved signature and initials, placed with one click; draw pad with Undo and Clear.
- New: Flatten, redaction presets, a check for fake (cover-up) redactions, Compare Files, Word Count,
  movable tabs and middle-click to close a tab.
- Placing boxes and shapes uses a small crosshair pointer instead of lines across the whole view.
- Security: hardened against malicious PDF files (decompression limits, xref/predictor/run-length
  bounds, nesting limits, huge image/function sizes, PKCS#12 iteration cap) and a fixed crash on
  cropped images (upstream #431).

* Sun Oct 11 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.13-1
- Firehouse 360: the QR code and the "Verify:" line on a signature are links - a click opens the
  verify page (the text of a signature is drawn as outlines, so it can't be selected).
- Placing a signature: a hint under it shows that + / - (or Ctrl + mouse wheel) change its size.

* Sun Oct 11 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.12-1
- Fixed: after signing, "Open the signed document now?" showed the old page when the signed copy
  was saved over a file that was already open - the new signature (and its Firehouse 360 QR code)
  only appeared after closing and reopening. The open document is now read again at once.
- Firehouse 360: only signatures with a certificate issued by your department's authority get the
  verify code and QR code - a personal or self-made certificate signs as before.
- Certificates issued by a department are listed as "Dept: <name>", so they are not mistaken for a
  personal certificate with the same name.

* Sun Oct 11 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.11-1
- New: connect PDF Fire to your department's Firehouse 360 (Sign > Firehouse 360, off unless you
  turn it on). Every signature then gets a verify code and a QR code that anyone can check at
  firehouse360.com/verify - only the verification details are sent, never the document. Signing
  works offline too; the details are sent when the computer is online again.
- New: the department's authority and revocation list are trusted from Firehouse 360, and a member
  can keep an encrypted copy of their certificate online (locked with their own passphrase).
- Department Certificates: the examples are generic (Name VFD); the revocation list address comes
  from Firehouse 360 (filled in when connected); Open Authority lets you pick any file in the
  authority's folder instead of a folder picker that greyed every file out.

* Sun Oct 11 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.10-1
- Scanning: "Make the scanned pages searchable" now really recognizes the text. Before, the
  scanned pages were added without any text, even with the box ticked.
- Text recognition (OCR): pages turned sideways or upside down (for example a wide table scanned
  upright) are recognized the right way up; before, their text came out as nonsense.
- Forms: check boxes made by other programs without a "checked" picture can be ticked; a check
  box keeps its own look when it is unticked again; combo and list boxes use their own font
  settings; text in forms that ask the viewer to draw the fields is shown.
- Signature fields no longer draw their own X and line, which could cover a line of the form.
- GNOME Software shows a full PDF Fire page (description, screenshots, licence).

* Sat Oct 10 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.9-1
- Signature on the page: the handwritten name at the left, the details at the right of it -
  signed by, date, reason, and the operating system, computer and IP addresses (local and public)
  when they are chosen under Signing record (they were only recorded inside the signature).
- Sign dialog: the look of the signature is next to the signing record, so the dialog fits a
  laptop screen; the preview no longer covers the text under it, and it shows the chosen details.
- The contact info is shown on the signature (under the reason).
- Signing record: the operating system and the public IP address are recorded (and shown) by
  default; they are switched on once after the update, then your own choice is kept.

* Thu Oct 08 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.8-1
- Saving a large document (hundreds of MB) no longer freezes the window: the file is written in
  the background with a progress window, so the desktop does not report "not responding".
- Redaction: the Overlay text in the properties of a redaction box (right-click > Edit > Redact)
  is shown on the box while you work and written on it in the redacted copy - any word per box
  (SSN, ACCOUNT...). Boxes without their own text get the "Text on the box" choice as before.
- Advanced Find (also opened by Mark Found Text) is a panel at the right side with a visible
  close button - it used to take the bottom half of the window.
- The color and pen width of the comment, drawing and redaction tools are in a Tool Options
  panel at the right side instead of a small window over the page, with one-click colors.

* Wed Oct 07 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.7-1
- Scanning: a second click on Scan while the scanner was starting began a second scan; the
  "scanner is busy" message then got stuck behind the progress window and the program froze.
  The buttons are now off while the scanner works, and closing the window asks before scanned
  pages are thrown away.
- Create Redacted Document: "Text on the box" - a plain box (as before), or REDACTED written in
  white or red in the centre of every redacted box.
- Page thumbnails: deleting, rotating or moving pages no longer switches the side panel to the
  bookmarks - the thumbnails stay where they were. New Select button: click several pages, then
  right-click to rotate, move, extract or delete them all (the Delete key works too); a click
  still shows the page. Rotated and moved pages stay selected.

* Mon Oct 05 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.6-1
- Smooth scrolling on pages that are slow to draw (forms whose dotted lines are made of thousands
  of tiny pattern tiles took up to 170 ms per frame): such a page is drawn once at the current
  zoom and the picture is reused while scrolling.
- Options > UI > Opened documents: "Remember documents I open" (off = no recent list, no last
  page, no page layout, no last folder; what was remembered is erased) and "Reopen at the page
  where I left off".

* Mon Oct 05 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.5-1
- PDF files whose names end in .PDF or any other mix of capitals (common for bank statements and scanners) now show
  in Open, Insert Pages and the other file pickers; an All files choice was added as well.

* Sat Oct 03 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.4-1
- Scanning: document feeders scan every page (the second page failed with "Invalid argument"),
  pages get their real size, new Page size choice (Letter, Legal, A4) so letter sheets are not
  scanned legal-length, and the scanned pages can be browsed, rotated, reordered and deleted
  before they are inserted. Clear messages for a jammed feeder; pages scanned before are kept.
- Scanned pages look sharp on screen: smooth pictures are on by default.

* Sat Oct 03 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.3-1
- A start, which never finished, is noticed at the next start: the saved settings are set
  aside (kept as a backup) and PDF Fire starts with its defaults.
- Closing a document or PDF Fire while reading aloud stops the reading first; the sidebar
  is not restored without a document (a Windows PC froze at every start after that).

* Fri Oct 02 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.2-1
- Read Aloud: the voice plays on the speaker the system uses (Qt 6.10's PipeWire backend
  did not see all outputs, e.g. Bluetooth speakers, and played into the wrong one).
- An install from the downloaded file adds the update repository, so updates arrive with
  the other updates (removed again with the package; REPO_ADD=false in /etc/default/pdf-fire).

* Fri Oct 02 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.1-1
- Add Text: click anywhere on a page and type (typewriter text, editable later).
- Document Info with the protection status in plain words; a bar above protected documents;
  Protect > Enter Password (the permissions password unlocks the restricted tools).
- Form fields: no outline by default; fonts, text colour, dashed / underline borders,
  multi-line, scroll, comb, password and spelling options; quick options in the right-click menu.

* Thu Oct 01 2026 PDF Fire <pdffire.constant740@passmail.net> - 0.1.0-1
- Local build. See pdf-fire-PLAN.md for the change list.
