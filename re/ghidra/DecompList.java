// Ghidra headless script: for each hex address in a list file, create a function there unless the
// address already lies inside another function (e.g. a jump-table target), then append the
// decompilation to an output file.  Args: <out.c> <addresses.txt>
// Used to recover methods reachable only through vtables, which auto-analysis misses.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import java.io.*;
import java.nio.file.*;
public class DecompList extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs();
    DecompInterface di = new DecompInterface(); di.openProgram(currentProgram);
    int made = 0, skipped = 0;
    try (PrintWriter w = new PrintWriter(new FileWriter(a[0], true))) {
      for (String line : Files.readAllLines(Paths.get(a[1]))) {
        line = line.trim();
        if (line.isEmpty()) continue;
        Address addr = toAddr(Long.parseLong(line, 16));
        Function f = getFunctionAt(addr);
        if (f == null) {
          Function c = getFunctionContaining(addr);
          if (c != null) { skipped++; continue; }
          disassemble(addr);
          new CreateFunctionCmd(addr).applyTo(currentProgram);
          f = getFunctionAt(addr);
          if (f == null) { w.println("// ==== FAILED @ " + line); continue; }
          made++;
        }
        DecompileResults r = di.decompileFunction(f, 60, monitor);
        w.println("// ==== " + f.getName() + " @ " + f.getEntryPoint());
        w.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// failed " + r.getErrorMessage());
      }
    }
    println("DecompList: created " + made + ", skipped " + skipped + " inside existing functions");
  }
}
