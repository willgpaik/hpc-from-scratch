#include <mpi.h>
#include <iostream>
#include <vector>

int main(int argc, char** argv) {
    // Initialize the MPI environment
    MPI_Init(&argc, &argv);

    // Get the total number of ranks
    int world_size;
    MPI_Comm_size(MPI_COMM_WORLD, &world_size);

    // Get the rank of the current process
    int world_rank;
    MPI_Comm_rank(MPI_COMM_WORLD, &world_rank);

    // Get the name of the processor (hostname)
    std::vector<char> processor_name(MPI_MAX_PROCESSOR_NAME);
    int name_len;
    MPI_Get_processor_name(processor_name.data(), &name_len);

    // Print the hello message from each rank
    std::cout << "Hello World! from rank " << world_rank 
              << " out of " << world_size 
              << " running on host: " << processor_name.data() 
              << std::endl;

    // Finalize the MPI environment
    MPI_Finalize();
    return 0;
}
