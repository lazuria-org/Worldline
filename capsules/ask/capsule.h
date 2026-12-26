/* ask, the program: puts situations to the original game and keeps what it answers.
 *   ask ORIGINAL KEPT SITUATION...
 * ORIGINAL is a program. Alone, it prints who it is: one line that changes when anything it is made of changes. With a
 * situation, it prints the trace. The situations are asked in the order given, as many
 * at once as the CPUs it may use (`taskset` lends it fewer), behind whatever else the computer is doing.
 * KEPT is a folder. For each answer it holds a file, named by who answered and what was asked, with the hash of the trace.
 * What is kept is not asked again. Nothing is kept of an answer that did not come whole, so stopping is always safe.
 * Exit codes: 0 every situation has an answer, 2 could not run, 4 some have none. */
