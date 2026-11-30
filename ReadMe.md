# Computer Graphics Metafile

The Computer Graphics Metafile (CGM) is an ISO/ANSI standard for the
interchange of 2D picture descriptions [created in 1986](https://en.wikipedia.org/wiki/Computer_Graphics_Metafile).  Graphical data
for interchange must conform to uniform semantics in different software
applications in order for the interchange to be useflu.  CGM defines the
semantics of the data elements in a
[functional specifiation](doc/ISO_IEC_8632-1_1999%28E%29%20CGM%20Functional%20Specification.pdf),
and one or more element encodings.

When CGM was originally defined, three encodings were standardized: binary,
character and clear text.  The [binary](doc/ISO_IEC_8632-3_1999%28E%29%20CGM%20Binary%20Encoding.pdf)
and [clear text](doc/ISO_IEC_8632-4_1999%28E%29%20CGM%20Clear%20Text%20Encoding.pdf) encodings
are publicly documented, while the character encoding is considered obsolete.

CGM is not to be confused with the metafile format described in Annex E to
the [Graphical Kernel System](https://en.wikipedia.org/wiki/Graphical_Kernel_System) standard,
often referred to as a GKS Metafile (GKSM).  GKS metafiles map directly to the
functional specification of GKS, whereas the CGM functional description provides
for some facililities that cannot be directly expressed by standard GKS functions.

# This Library

This C++17 library reads and writes ISO/IEC 8632 metafiles in binary and
clear text. It supports the element families introduced in versions 1–4.
Use `<cgm/cgm.h>` to write to a `std::ostream` and `<cgm/reader.h>`
to read typed events from a `std::istream`. The writer originated in the
[GR Framework](https://github.com/sciapp/gr/tree/v0.4.0/lib/gks).

The API supports integer and real VDC, explicit picture and application
structure directories, and encoding-specific precision declarations.
The character encoding and vendor-specific rendering semantics are
outside the library's scope. Applications supply registered extension
data and interpret vendor records.

See the [element coverage audit](doc/element-coverage.md) for the
catalogue, conformance fixtures, and open follow-up work.

## Clear-text coding environments

The default clear-text factory writes a standalone metafile. Pass an
`Iso2022ClearText` value to the alternate factory to emit the designation
and return sequences from ISO/IEC 8632-4 §5.3 around each metafile. Set
`finalByte` to the designation for the ISO 646 coding environment agreed
with the receiving application. Supply strings already encoded in that
environment. The library writes the bytes provided by the application
and quotes the CGM string delimiters. Use the same designation with
`createReader` to read a framed stream. Between pictures, the reader
can process a return followed by a new designation. Applications handle
any intervening ISO 2022 content.

This library is intended for use in historical simulations of graphic
environments and in particular is intended to serve as the basis for
reading and writing CGM files via a [GKS](http://github.com/LegalizeAdulthood/gks)
metafile workstation type.  The original code was created purely for such
a metafile output (MO) workstation in the implementation of GKS for the GR Framework.

It is useful to have a generic CGM library for the purposes of
other CGM tools such as analyzers, inspectors, encoding converters, etc.

To achieve the goals beyond of a GKS MO workstation with the assumed constraints,
new code will need to be written.  However, starting from an existing implementation
is easier than starting from scratch.

# Building

This repository uses [VcPkg](https://github.com/microsoft/vcpkg) to obtain the
[Catch2](https://github.com/catchorg/Catch2) unit test framework and
uses [CMake](http://cmake.org) to describe the build.  Clone the VcPkg repo
from github to somewhere on your machine and invoke the bootstrap script in
the repo to get vcpkg downloaded and configured.  Then invoke CMake using
the toolchain file provided by vcpkg to generate the necessary build files.

```cmd
> cmake -B [build directory] -S . -DCMAKE_TOOLCHAIN_FILE=[path to vcpkg]/scripts/buildsystems/vcpkg.cmake
> cmake --build [build directory]
```

Once you've generated the necessary build files with CMake, you will have a target
for the library and a target for the test executable.
