# Calculator

Calculator for Cutefish Desktop, with arithmetic, scientific functions, and
offline unit conversion.

<p>
  <img src="screenshots/calculator.png" alt="Basic mode showing an expression and recent calculations" width="250">
  <img src="screenshots/calculator-convert.png" alt="Convert mode showing 1500 megabytes equal to 1.5 gigabytes" width="293">
</p>

## Modes

Choose a mode in the window header or the **View** menu.

| Mode | Shortcut | What you can do |
| --- | --- | --- |
| **Basic** | Ctrl+1 | Calculate with arithmetic and percentages and review recent results. |
| **Scientific** | Ctrl+2 | Use parentheses, powers, roots, factorials, logarithms, trigonometry, and constants. Switch between degrees and radians with **Deg** or **Rad**. Type `E` to enter an exponent, as in `6.02E23`. |
| **Convert** | Ctrl+3 | Convert fixed units in 14 categories, including data storage, speed, temperature, length, mass, and volume. |

<details>
<summary>Scientific mode</summary>

<img src="screenshots/calculator-scientific.png" alt="Scientific mode with function buttons alongside the arithmetic keypad" width="625">

</details>

In **Convert**, choose a category and the **From** and **To** units. The result
updates as you type. **Swap** reverses the units and puts the converted amount
in the input. **Ctrl+C** copies the result and **Ctrl+V** pastes into the input.

For example, 1500 **MB** converts to 1.5 **GB**, 1024 **MiB** converts to 1
**GiB**, and 10 **kn** converts to 18.52 **km/h**.

## Build and run

You need CMake 3.16 or newer, a C++20 compiler, and Cutefish Toolkit with its
CMake development files. Gettext is needed to build translations.

From the repository root:

```sh
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build --parallel
./build/cutefish-calculator
```

To install the build, run `cmake --install build` with permission to write to
your configured installation prefix. Set `-DCMAKE_INSTALL_PREFIX` at configure
time to choose another location.

## Tests

Install GoogleTest development files, such as `libgtest-dev` on Debian, and
reconfigure with tests enabled.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
(cd build && ctest --output-on-failure)
```

The suite covers the calculation engine, keyboard and menu interactions, and
headless layout. To capture all three modes from the test build, run
`./build/tests/calculator-capture /tmp/calculator-screenshots`. The tool
also accepts a scale and an optional `dark` argument.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
