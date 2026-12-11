
#include <iostream>
#include "../src/core/array.h"

using namespace std;

int main()
{
    Array<int> numbers;

    cout << "Inserting elements:" << endl;

    numbers.insert(10);
    numbers.insert(20);
    numbers.insert(30);
    numbers.insert(40);

    numbers.display();

    cout << "\nInserting 50 to test resizing:" << endl;

    numbers.insert(50);

    numbers.display();

    cout << "Size: " << numbers.size() << endl;
    cout << "Capacity: " << numbers.getCapacity() << endl;

    cout << "\nElement at index 2: ";
    cout << numbers.get(2) << endl;

    cout << "\nRemoving element at index 1:" << endl;

    numbers.remove(1);

    numbers.display();

    cout << "\nTesting copy constructor:" << endl;

    Array<int> copiedNumbers(numbers);

    copiedNumbers.display();

    return 0;
}
