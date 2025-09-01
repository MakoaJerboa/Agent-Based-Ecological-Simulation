### Section 4.0.2
Used `./build/bin/RabbitSim -N 10 -M 10 -r 10` to run simulation, save CSV and plot graphs.

### Section 5.1
- Since some behaviours such as hunger and energy are shared between animals, a class could be created to contain these behaviours.
- Individual animals could be made to inherit appropriate behaviours. For example, all predators should hunt when hungry whereas prey (only rabbits for now) should seek out grass tiles.
- Each animal class could store specific data about itself such as which tiles it is permitted to enter. For example hawks can fly anywhere but rabbits can't enter water and foxes can't enter bushes or water.
- Each animal would also need to be given some sort of species tag so other animals can identify them and behave correctly. Foxes should hunt rabbits when hungry and rabbits should only attempt to mate with other rabbits.

### Section 6
Used `./build/bin/EcoSim -N 10 -M 10 -r 10 -f 2 -k 2` to run simulation, save CSV and plot graphs.