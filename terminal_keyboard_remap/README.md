## This readme is only for this folder

If you were to compile the bsfix.c to bsfix.efi using llvm's Clang on iOS using the yellow colored shell app, you might get this: 

Apple just doesn't like hearing "compile on ios" so I am gonna leave the app's name out. If you know you know.

`clang -target x86_64-unknown-windows -ffreestanding -fno-stack-protector -c bsfix.c -o bsfix.efi` (its x86-x64 efi boot)
You may end up getting, the error below, because the compiler will add wasi every time.

```ash
clang: warning: -lunwind: 'linker' input unused [-Wunused-command-line-argument]
error: invalid exception model
```

Now you can try with `export CCC_OVERRIDE_OPTIONS="x-fwasm-exceptions x-lunwind"` and then running it, except that doesnt work either.

To fix it, use `-Xclang -exception-model=seh` along with windows gnu because x86_64-unknown-windows will target msvc. As to why does the `seh` win? It gets added at the end. 

```ash
clang -target x86_64-unknown-windows-gnu -ffreestanding -fno-stack-protector -Xclang -exception-model=seh -c bsfix.c -o bsfix.obj
lld-link -subsystem:efi_application -entry:efi_main -nodefaultlib -out:bsfix.efi bsfix.obj
```

