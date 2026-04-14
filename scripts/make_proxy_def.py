import sys
import os

try:
    import pefile
except ImportError:
    print("Error: The 'pefile' module is not installed. Run: pip install pefile")
    sys.exit(1)

# Creates a .def file that can be passed to the compiler for DLL proxying.
# It's slightly more convenient to use the pefile python library rather than expecting the user to have Window's
# build tools installed for bindump.exe, then still requiring an additional preprocessing step.

def generate_def(dll_path, dll_prefix, output_filename):
    if not os.path.exists(dll_path):
        print(f"File not found: {dll_path}")
        return

    pe = pefile.PE(dll_path)
    dll_filename = os.path.basename(dll_path)
    base_name = os.path.splitext(dll_filename)[0]

    def_filename = f"{output_filename}.def"
    original_dll_name = f"{dll_prefix}{base_name}"

    if not hasattr(pe, 'DIRECTORY_ENTRY_EXPORT'):
        print(f"No exports found in {dll_filename}")
        return

    with open(def_filename, "w") as f:
        f.write(f'LIBRARY "{base_name}"\n')
        f.write("EXPORTS\n")

        count = 0
        for exp in pe.DIRECTORY_ENTRY_EXPORT.symbols:
            if exp.name:
                func_name = exp.name.decode("utf-8")
                # Format: FuncName=OriginalDllName.FuncName @Ordinal
                f.write(f"    {func_name}={original_dll_name}.{func_name} @{exp.ordinal}\n")
                count += 1
            else:
                f.write(f"    ; Export by ordinal only: @{exp.ordinal}\n")

    print(f"Exported {count} functions to {def_filename}.")

def main():
    dll_prefix = "original_"
    output_filename = "proxy"

    if len(sys.argv) < 2:
        print("Usage: python make_proxy_def.py <path_to_dll>")
    else:
        generate_def(sys.argv[1], dll_prefix, output_filename)

if __name__ == "__main__":
    main()
