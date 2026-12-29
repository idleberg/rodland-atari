// Adds the hardware's registers to the entry image and applies the symbols file:
// every address gets its label, kind "vec" also a pointer, and "code" is
// disassembled and becomes a function. Adapted from the arcade port's script of
// the same name.
// Usage: -preScript SymbolsImport.java re/symbols.txt
//@category Rodland

import java.math.BigInteger;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.PointerDataType;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.SourceType;

public class SymbolsImport extends GhidraScript {

    private static final long CODE = 0x1000, VARS = 0x12470;

    // The game reaches all of them by short addresses, which Ghidra extends to 32 bits:
    // $8240.w is $FFFF8240 there, not $FF8240.
    private void registers(String name, long start, long size) throws Exception {
        MemoryBlock b = currentProgram.getMemory()
            .createUninitializedBlock(name, toAddr(0xFFFF0000L | start), size, false);
        b.setVolatile(true);
        b.setWrite(true);
    }

    @Override
    protected void run() throws Exception {
        Path path = Path.of(getScriptArgs()[0]);
        registers("SHIFTER", 0x8200, 0x62);
        registers("FLOPPY", 0x8604, 0xA);
        registers("PSG", 0x8800, 0x4);
        registers("MFP", 0xFA00, 0x30);
        registers("ACIA", 0xFC00, 0x8);

        // A6 always points to the variables, so this names them wherever they're used
        currentProgram.getProgramContext().setValue(currentProgram.getRegister("A6"), toAddr(CODE),
            toAddr(VARS - 1), BigInteger.valueOf(VARS));

        int n = 0;
        for (String line : Files.readAllLines(path)) {
            line = line.strip();
            if (line.isEmpty() || line.startsWith("#")) {
                continue;
            }
            String[] f = line.split("\\s+");
            Address addr = toAddr(Long.parseLong(f[0], 16));
            if (!currentProgram.getMemory().contains(addr) ||
                !List.of("code", "data", "reg", "vec").contains(f[2])) {
                throw new IllegalArgumentException("wrong address or kind: " + line);
            }
            createLabel(addr, f[1], true, SourceType.USER_DEFINED);
            if (f[2].equals("vec")) {
                createData(addr, PointerDataType.dataType);
            } else if (f[2].equals("code")) {
                disassemble(addr);
                if (getFunctionAt(addr) == null && createFunction(addr, f[1]) == null) {
                    throw new IllegalArgumentException("no function can start there: " + line);
                }
            }
            n++;
        }
        println("SymbolsImport: applied " + n + " symbols from " + path);
    }
}
